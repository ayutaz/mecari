# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""vast.ai インスタンス上で動く制御サーバ（標準ライブラリのみ。onstart で埋め込んで起動する）。

SSH を使わずに 1 台の GPU で複数モデルを順に vLLM で配信するため、次を HTTP（トークン必須）で受け付ける:
  GET  /status            状態（ダウンロード・配信中のモデル・段階・ログ末尾・診断）
  POST /serve {model,args} 今の vLLM を止め、model を args 付きで起動（ダウンロード完了を待つ）
  GET/POST /v1/...         vLLM（127.0.0.1 だけで待ち受け）への中継。vLLM のポートは外に公開しない
応答に含まれるトークン（vLLM のログに引数として出る）は *** に置き換える。
起動時に KEIHAN_MODELS の順で HF からのダウンロードを裏で始める（配信と並行）。
"""
import hmac
import json
import os
import shutil
import signal
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

TOKEN = os.environ["KEIHAN_TOKEN"]
CTL_PORT = int(os.environ.get("KEIHAN_CTL_PORT", "8001"))
VLLM_PORT = int(os.environ.get("KEIHAN_VLLM_PORT", "8000"))
MODELS = [m for m in os.environ.get("KEIHAN_MODELS", "").split(",") if m]
LOG = os.environ.get("KEIHAN_LOG", "/keihan/vllm.log")
SKIP_DL = os.environ.get("KEIHAN_SKIP_DOWNLOAD") == "1"
IGNORE = ["original/*", "metal/*", "*.gguf", "*.pth"]  # gpt-oss の重複重み（original/, metal/）は不要
# vast の SSH 起動では torchcodec の共有ライブラリが読めず OSError になり、vLLM の import が落ちることがある
# （vLLM は ImportError / RuntimeError しか捕まえない）。音声・動画は使わないので、その場合は無効化する。
CODEC_PROBE = os.environ.get("KEIHAN_CODEC_PROBE", "torchcodec.decoders")
PREFLIGHT_IMPORT = os.environ.get("KEIHAN_PREFLIGHT_IMPORT", "vllm.entrypoints.openai.api_server")


def _vllm_cmd():
    if os.environ.get("KEIHAN_VLLM_CMD"):
        return json.loads(os.environ["KEIHAN_VLLM_CMD"])
    exe = shutil.which("vllm")
    return [exe, "serve"] if exe else [sys.executable, "-m", "vllm.entrypoints.cli.main", "serve"]


S = {"downloads": {m: "pending" for m in MODELS}, "model": None, "args": None, "phase": "idle", "rc": None,
     "gen": 0, "started": time.time(), "preflight": "running", "fixes": []}


SHIM_DIR = os.environ.get("KEIHAN_SHIM_DIR", "/keihan/shim")
SHIM = []  # 有効にした shim ディレクトリ（vLLM と確認用の子プロセスの PYTHONPATH の先頭に入れる）


def _env():
    env = dict(os.environ)
    if SHIM:
        env["PYTHONPATH"] = os.pathsep.join(SHIM + [p for p in [env.get("PYTHONPATH")] if p])
    return env


def _py(code, timeout=600):
    r = subprocess.run([sys.executable, "-c", code], capture_output=True, text=True, timeout=timeout, env=_env())
    return r.returncode, (r.stdout + r.stderr)


def _preflight():
    """起動時に 1 回: 壊れた codec を無効化し、vLLM が import できるか確かめる（結果は /status の preflight）。
    無効化は、ImportError を出すだけの同名パッケージ（shim）を PYTHONPATH の先頭に置いて行う（イメージは触らない）。"""
    try:
        top = CODEC_PROBE.split(".")[0]
        rc, out = _py(f"import {CODEC_PROBE}")
        if rc != 0 and "OSError" in out:
            os.makedirs(os.path.join(SHIM_DIR, top), exist_ok=True)
            with open(os.path.join(SHIM_DIR, top, "__init__.py"), "w") as f:
                f.write(f"raise ImportError('{top} disabled')\n")
            SHIM.append(SHIM_DIR)
            cause = [ln for ln in out.splitlines() if "rror" in ln][-3:]
            S["fixes"].append(f"shimmed {top} via {SHIM_DIR} (import raised OSError: {' | '.join(cause)})"[:600])
        rc, out = _py(f"import {PREFLIGHT_IMPORT}")
        S["preflight"] = "ok" if rc == 0 else "error: " + " | ".join(out.splitlines()[-15:])
    except Exception as e:
        S["preflight"] = f"error: {e!r}"

LOCK = threading.Lock()
PROC = [None]


def _tail(n=60):
    try:
        with open(LOG, "rb") as f:
            f.seek(0, 2)
            f.seek(max(0, f.tell() - 20000))
            return f.read().decode("utf-8", "replace").splitlines()[-n:]
    except OSError:
        return []


def _downloader():
    for m in MODELS:
        S["downloads"][m] = "downloading"
        if SKIP_DL:
            S["downloads"][m] = "done"
            continue
        for attempt in range(3):
            try:
                from huggingface_hub import snapshot_download

                snapshot_download(m, ignore_patterns=IGNORE)
                S["downloads"][m] = "done"
                break
            except Exception as e:
                S["downloads"][m] = f"error (try {attempt + 1}): {e!r}"[:400]
                time.sleep(10)


def _stop():
    p = PROC[0]
    if p is not None and p.poll() is None:
        try:
            os.killpg(p.pid, signal.SIGTERM)
            p.wait(60)
        except Exception:
            try:
                os.killpg(p.pid, signal.SIGKILL)
                p.wait(30)
            except Exception:
                pass
    PROC[0] = None


def _run(gen, model, args):
    while S["downloads"].get(model, "done") not in ("done",) and not str(S["downloads"][model]).startswith("error (try 3)"):
        if S["gen"] != gen:
            return
        time.sleep(2)
    if S["gen"] != gen:
        return
    cmd = _vllm_cmd() + [model, "--host", "127.0.0.1", "--port", str(VLLM_PORT), "--api-key", TOKEN] + list(args)
    with LOCK:
        if S["gen"] != gen:
            return
        os.makedirs(os.path.dirname(LOG) or ".", exist_ok=True)
        with open(LOG, "ab") as f:
            f.write(f"\n===== serve {model} {args}\n".encode())
            f.flush()
            PROC[0] = p = subprocess.Popen(cmd, stdout=f, stderr=subprocess.STDOUT, start_new_session=True, env=_env())
        S["phase"] = "loading"
    req = urllib.request.Request(f"http://127.0.0.1:{VLLM_PORT}/v1/models",
                                 headers={"Authorization": f"Bearer {TOKEN}"})
    while S["gen"] == gen:
        if p.poll() is not None:
            S["phase"], S["rc"] = "failed", p.returncode
            return
        try:
            urllib.request.urlopen(req, timeout=5).read()
            S["phase"] = "ready"
            return
        except Exception:
            time.sleep(2)


def serve(model, args):
    with LOCK:
        S["gen"] += 1
        gen = S["gen"]
        _stop()
        S.update(model=model, args=list(args), phase="waiting_download", rc=None)
    threading.Thread(target=_run, args=(gen, model, args), daemon=True).start()


class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def _auth(self):
        got = self.headers.get("Authorization", "")
        if not hmac.compare_digest(got.encode(), f"Bearer {TOKEN}".encode()):
            self._send(401, {"error": "unauthorized"})
            return False
        return True

    def _send(self, code, obj, raw=None):
        body = raw if raw is not None else json.dumps(obj, ensure_ascii=False).replace(TOKEN, "***").encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _proxy(self, method):
        n = int(self.headers.get("Content-Length", "0") or 0)
        req = urllib.request.Request(f"http://127.0.0.1:{VLLM_PORT}{self.path}", data=self.rfile.read(n) if n else None,
                                     method=method, headers={"Authorization": f"Bearer {TOKEN}",
                                                             "Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(req, timeout=3600) as r:
                self._send(r.status, None, r.read())
        except urllib.error.HTTPError as e:
            self._send(e.code, None, e.read())
        except Exception as e:
            self._send(502, {"error": repr(e)})

    def do_GET(self):
        if not self._auth():
            return
        if self.path.startswith("/v1/"):
            self._proxy("GET")
        elif self.path == "/status":
            st = {k: v for k, v in S.items()}
            st["downloads"] = dict(S["downloads"])
            st["log_tail"] = _tail()
            try:  # onstart の長さ制限のため診断は最小限
                st["diag"] = {"disk_free_gb": shutil.disk_usage("/").free // 10 ** 9}
            except Exception as e:
                st["diag"] = {"disk_free_gb": repr(e)}
            self._send(200, st)
        else:
            self._send(404, {"error": "not found"})

    def do_POST(self):
        if not self._auth():
            return
        if self.path.startswith("/v1/"):
            return self._proxy("POST")
        try:
            body = json.loads(self.rfile.read(int(self.headers.get("Content-Length", "0") or 0)) or b"{}")
        except Exception:
            self._send(400, {"error": "bad json"})
            return
        if self.path == "/serve" and isinstance(body.get("model"), str):
            serve(body["model"], [str(a) for a in body.get("args", [])])
            self._send(200, {"ok": True})
        else:
            self._send(404, {"error": "not found"})


def main():
    signal.signal(signal.SIGTERM, lambda *a: sys.exit(0))  # 終了時に vLLM も止める（finally）
    threading.Thread(target=_downloader, daemon=True).start()
    threading.Thread(target=_preflight, daemon=True).start()
    ThreadingHTTPServer(("0.0.0.0", CTL_PORT), H).serve_forever()


if __name__ == "__main__":
    try:
        main()
    finally:
        _stop()
