# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""学習用の制御サーバ。vast インスタンスの onstart で起動する（標準ライブラリだけ。SSH は使わない）。
全ての要求に Bearer トークンが要る。作業ディレクトリ（KEIHAN_WORK）の中のファイルだけを扱う。
  GET  /status            {"phase": idle|running|done, "rc", "log_tail", "files": {名前: バイト数}}
  PUT  /files/<名前>       本文をファイルに書く（書き終えてから名前を付け替える）
  GET  /files/<名前>       ファイルを返す
  POST /run {"script": 名前}  bash <名前> を作業ディレクトリで実行する（同時に 1 本。出力は run.log）
"""
import hmac
import json
import os
import re
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

TOKEN = os.environ.get("KEIHAN_TOKEN", "")
PORT = int(os.environ.get("KEIHAN_CTL_PORT", "8001"))
WORK = os.environ.get("KEIHAN_WORK", "/keihan/w")
NAME = re.compile(r"^[A-Za-z0-9][A-Za-z0-9._-]*$")
S = {"phase": "idle", "rc": None}
LOCK = threading.Lock()


def _tail(n=8000):
    try:
        with open(os.path.join(WORK, "run.log"), "rb") as f:
            f.seek(0, 2)
            f.seek(max(0, f.tell() - n))
            return f.read().decode("utf-8", "replace")
    except OSError:
        return ""


def _job(script):
    with open(os.path.join(WORK, "run.log"), "ab") as log:
        rc = subprocess.call(["bash", script], cwd=WORK, stdout=log, stderr=subprocess.STDOUT)
    with LOCK:
        S.update(phase="done", rc=rc)


class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def _send(self, code, obj):
        body = json.dumps(obj, ensure_ascii=False).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _ok(self):
        if hmac.compare_digest(self.headers.get("Authorization", "").encode(), f"Bearer {TOKEN}".encode()):
            return True
        self._send(401, {"error": "unauthorized"})
        return False

    def _path(self):
        name = self.path[len("/files/"):] if self.path.startswith("/files/") else ""
        if not NAME.match(name):
            self._send(400, {"error": "bad name"})
            return None
        return os.path.join(WORK, name)

    def do_GET(self):
        if not self._ok():
            return
        if self.path == "/status":
            with LOCK:
                st = dict(S)
            st["log_tail"] = _tail()
            st["files"] = {f: os.path.getsize(os.path.join(WORK, f)) for f in sorted(os.listdir(WORK))
                           if os.path.isfile(os.path.join(WORK, f))}
            return self._send(200, st)
        p = self._path()
        if p is None:
            return
        if not os.path.isfile(p):
            return self._send(404, {"error": "no such file"})
        self.send_response(200)
        self.send_header("Content-Type", "application/octet-stream")
        self.send_header("Content-Length", str(os.path.getsize(p)))
        self.end_headers()
        with open(p, "rb") as f:
            while True:
                b = f.read(1 << 20)
                if not b:
                    break
                self.wfile.write(b)

    def do_PUT(self):
        if not self._ok():
            return
        p = self._path()
        if p is None:
            return
        n = int(self.headers.get("Content-Length", "0") or 0)
        tmp = p + ".part"
        with open(tmp, "wb") as f:
            while n > 0:
                b = self.rfile.read(min(n, 1 << 20))
                if not b:
                    break
                f.write(b)
                n -= len(b)
        if n:
            os.remove(tmp)
            return self._send(400, {"error": "short body"})
        os.replace(tmp, p)
        self._send(200, {"ok": True, "size": os.path.getsize(p)})

    def do_POST(self):
        if not self._ok():
            return
        try:
            body = json.loads(self.rfile.read(int(self.headers.get("Content-Length", "0") or 0)) or b"{}")
        except ValueError:
            return self._send(400, {"error": "bad json"})
        script = body.get("script", "")
        if self.path != "/run" or not NAME.match(script) or not os.path.isfile(os.path.join(WORK, script)):
            return self._send(400, {"error": "bad request"})
        with LOCK:
            if S["phase"] == "running":
                return self._send(409, {"error": "already running"})
            S.update(phase="running", rc=None)
        threading.Thread(target=_job, args=(script,), daemon=True).start()
        self._send(200, {"ok": True})


def main():
    if len(TOKEN) < 16:
        sys.exit("KEIHAN_TOKEN (16 chars or more) is required")
    os.makedirs(WORK, exist_ok=True)
    ThreadingHTTPServer(("0.0.0.0", PORT), H).serve_forever()


if __name__ == "__main__":
    sys.exit(main())
