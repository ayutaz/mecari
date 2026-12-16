# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""インスタンス上の制御サーバ（ctl_server.py）とローカル側クライアント（remote.py）。
制御サーバは偽の vllm（標準ライブラリの HTTP サーバ）を起動させて、実プロセスで確かめる。"""
import base64
import gzip
import json
import os
import socket
import subprocess
import sys
import textwrap
import time

import pytest
import requests

from keihan_tools import vast
from keihan_tools.gen import remote

FAKE_VLLM = textwrap.dedent('''
    import json, sys
    from http.server import BaseHTTPRequestHandler, HTTPServer
    args = sys.argv[1:]
    model = args[0]
    port = int(args[args.index("--port") + 1])
    key = args[args.index("--api-key") + 1]
    host = args[args.index("--host") + 1]
    print("fake vllm args", args, flush=True)  # 本物の vLLM と同じく引数（トークン含む）がログに出る
    if "--import-codec" in args:
        try:
            import brokencodec  # 制御サーバの shim が効いていれば ImportError、効いていなければ OSError で落ちる
        except ImportError:
            pass
    if "--crash" in args:
        print("fake vllm: crashing on purpose", flush=True)
        sys.exit(3)
    class H(BaseHTTPRequestHandler):
        def log_message(self, *a): pass
        def do_GET(self):
            ok = self.headers.get("Authorization") == "Bearer " + key
            self.send_response((200 if self.path == "/v1/models" else 404) if ok else 401); self.end_headers()
            self.wfile.write(json.dumps({"data": [{"id": model}], "host": host}).encode())
        def do_POST(self):
            ok = self.headers.get("Authorization") == "Bearer " + key
            body = json.loads(self.rfile.read(int(self.headers.get("Content-Length", "0"))))
            self.send_response(200 if ok else 401); self.end_headers()
            self.wfile.write(json.dumps({"echo": body, "path": self.path}).encode())
    print("fake vllm serving", model, flush=True)
    HTTPServer(("127.0.0.1", port), H).serve_forever()
''')


TOKEN = "tok-SECRET-42"


def free_port():
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    p = s.getsockname()[1]
    s.close()
    return p


@pytest.fixture
def ctl(tmp_path):
    fake = tmp_path / "fake_vllm.py"
    fake.write_text(FAKE_VLLM)
    cport, vport = free_port(), free_port()
    env = dict(os.environ, KEIHAN_TOKEN=TOKEN, KEIHAN_CTL_PORT=str(cport), KEIHAN_VLLM_PORT=str(vport),
               KEIHAN_MODELS="m/one,m/two", KEIHAN_SKIP_DOWNLOAD="1", KEIHAN_LOG=str(tmp_path / "vllm.log"),
               KEIHAN_VLLM_CMD=json.dumps([sys.executable, str(fake)]))
    ctl_py = tmp_path / "ctl.py"
    ctl_py.write_text(remote.ctl_source())  # 実際に埋め込む（コメントを除いた）コードを動かす
    p = subprocess.Popen([sys.executable, str(ctl_py)], env=env)
    url = f"http://127.0.0.1:{cport}"
    for _ in range(100):
        try:
            requests.get(url + "/status", timeout=1)
            break
        except requests.ConnectionError:
            time.sleep(0.05)
    yield url, f"http://127.0.0.1:{vport}"
    p.terminate()
    p.wait(10)


def test_ctl_rejects_bad_token(ctl):
    url, _ = ctl
    assert requests.get(url + "/status", timeout=5).status_code == 401
    assert requests.get(url + "/status", headers={"Authorization": "Bearer nope"}, timeout=5).status_code == 401


def test_ctl_serves_and_switches_models(ctl):
    url, vurl = ctl
    r = remote.Remote(url, vurl, TOKEN, deadline_at=time.time() + 60)
    st = r.status()
    assert st["downloads"] == {"m/one": "done", "m/two": "done"}
    r.serve("m/one", ["--max-model-len", "8"])
    st = r.wait_ready("m/one", poll=0.1)
    assert st["phase"] == "ready" and st["args"] == ["--max-model-len", "8"]
    got = requests.get(vurl + "/v1/models", headers={"Authorization": "Bearer " + TOKEN}, timeout=5).json()
    assert got["data"][0]["id"] == "m/one"
    r.serve("m/two", [])
    r.wait_ready("m/two", poll=0.1)
    got = requests.get(vurl + "/v1/models", headers={"Authorization": "Bearer " + TOKEN}, timeout=5).json()
    assert got["data"][0]["id"] == "m/two"  # 前のモデルのプロセスは止まり、同じポートで次が起動している


def test_ctl_reports_failure_with_log_tail(ctl):
    url, vurl = ctl
    r = remote.Remote(url, vurl, TOKEN, deadline_at=time.time() + 60)
    r.serve("m/one", ["--crash"])
    with pytest.raises(remote.ServeFailed, match="crashing on purpose"):
        r.wait_ready("m/one", poll=0.1)


def test_wait_ready_respects_deadline():
    class Dead(remote.Remote):
        def status(self):
            raise requests.ConnectionError("not up yet")

    t = [0.0]
    r = Dead("http://x", "http://y", TOKEN, deadline_at=3.0)
    with pytest.raises(vast.BudgetExceeded):
        r.wait_ready("m", poll=1, sleep=lambda s: t.__setitem__(0, t[0] + s), now=lambda: t[0])


def test_onstart_script_embeds_ctl_and_settings():
    s = remote.onstart_script("tok123", ["a/b", "c/d"])
    assert "KEIHAN_TOKEN=tok123" in s and "KEIHAN_MODELS=a/b,c/d" in s
    b64 = s.split("echo ")[1].split(" |")[0]
    assert gzip.decompress(base64.b64decode(b64)).decode() == remote.ctl_source()
    assert len(s) < 4000  # vast の onstart 欄に収まる大きさ
    real = remote.onstart_script("x" * 32, ["openai/gpt-oss-120b", "tokyotech-llm/Qwen3-Swallow-32B-RL-v0.2",
                                            "google/gemma-4-31B-it"])
    assert len(real) < remote.ONSTART_MAX  # 実際のトークン長（token_urlsafe(24)）と 3 モデル名でも収まる
    remote.create_opts("x" * 32, ["openai/gpt-oss-120b", "tokyotech-llm/Qwen3-Swallow-32B-RL-v0.2",
                                  "google/gemma-4-31B-it"])  # 作成前の長さ確認を通る


def test_create_opts_expose_only_the_control_port():
    opts = remote.create_opts("tok", ["a/b"], disk=260)
    assert opts["env"] == {"-p 8001:8001": "1"}  # vLLM のポートは公開しない（制御サーバ経由のみ）
    assert opts["disk"] == 260 and "onstart" in opts and opts["runtype"] == "ssh_direc ssh_proxy"


def test_wait_up_and_wait_ready_give_up_after_max_wait():
    class Dead(remote.Remote):
        def status(self):
            raise requests.ConnectionError("down")

    t = [0.0]
    clock = dict(sleep=lambda s: t.__setitem__(0, t[0] + s), now=lambda: t[0])
    r = Dead("http://x", "http://y", TOKEN, deadline_at=10_000.0)
    with pytest.raises(TimeoutError):
        r.wait_up(poll=5, max_wait=30, **clock)
    with pytest.raises(TimeoutError):
        r.wait_ready("m", poll=5, max_wait=30, **clock)


@pytest.fixture
def ctl_broken(tmp_path):
    """torchcodec のように import 時に OSError を出すパッケージを置いた状態で制御サーバを起動する。"""
    lib = tmp_path / "lib"
    (lib / "brokencodec").mkdir(parents=True)
    (lib / "brokencodec" / "__init__.py").write_text('raise OSError("Could not load this library: x.so")\n')
    cport, vport = free_port(), free_port()
    fake = tmp_path / "fake_vllm.py"
    fake.write_text(FAKE_VLLM)
    env = dict(os.environ, KEIHAN_TOKEN=TOKEN, KEIHAN_CTL_PORT=str(cport), KEIHAN_VLLM_PORT=str(vport),
               KEIHAN_MODELS="", KEIHAN_SKIP_DOWNLOAD="1", KEIHAN_LOG=str(tmp_path / "vllm.log"),
               KEIHAN_CODEC_PROBE="brokencodec", KEIHAN_PREFLIGHT_IMPORT="json", PYTHONPATH=str(lib),
               KEIHAN_SHIM_DIR=str(tmp_path / "shim"), KEIHAN_VLLM_CMD=json.dumps([sys.executable, str(fake)]))
    ctl_py = tmp_path / "ctl.py"
    ctl_py.write_text(remote.ctl_source())  # 実際に埋め込む（コメントを除いた）コードを動かす
    p = subprocess.Popen([sys.executable, str(ctl_py)], env=env)
    url = f"http://127.0.0.1:{cport}"
    for _ in range(100):
        try:
            requests.get(url + "/status", timeout=1)
            break
        except requests.ConnectionError:
            time.sleep(0.05)
    yield url, lib, vport
    p.terminate()
    p.wait(10)


def test_preflight_disables_codec_that_raises_oserror(ctl_broken):
    url, lib, vport = ctl_broken
    r = remote.Remote(url, f"http://127.0.0.1:{vport}", TOKEN, deadline_at=time.time() + 60)
    st = r.wait_preflight(poll=0.1, max_wait=30)
    assert st["preflight"] == "ok"
    assert (lib / "brokencodec").exists()  # イメージ側のファイルは触らない（overlay では移動できない）
    assert any("brokencodec" in f for f in st["fixes"])
    r.serve("m/x", ["--import-codec"])  # vLLM の起動時にも shim が効く
    assert r.wait_ready("m/x", poll=0.1, max_wait=30)["phase"] == "ready"


def test_wait_preflight_raises_on_error():
    class Bad(remote.Remote):
        def status(self):
            return {"preflight": "error: ImportError: no vllm", "fixes": []}

    with pytest.raises(remote.ServeFailed, match="no vllm"):
        Bad("http://x", "http://y", TOKEN, deadline_at=None).wait_preflight(poll=0, max_wait=5)


def test_vllm_is_reached_only_through_the_authenticated_proxy(ctl):
    url, _ = ctl
    r = remote.Remote(url, url, TOKEN, deadline_at=time.time() + 60)
    r.serve("m/one", [])
    r.wait_ready("m/one", poll=0.1)
    got = requests.get(url + "/v1/models", headers={"Authorization": "Bearer " + TOKEN}, timeout=5).json()
    assert got["data"][0]["id"] == "m/one" and got["host"] == "127.0.0.1"  # vLLM はループバックのみ
    assert requests.get(url + "/v1/models", timeout=5).status_code == 401
    out = requests.post(url + "/v1/chat/completions", json={"x": 1}, headers={"Authorization": "Bearer " + TOKEN},
                        timeout=5).json()
    assert out == {"echo": {"x": 1}, "path": "/v1/chat/completions"}


def test_token_is_masked_in_status_and_errors(ctl):
    url, _ = ctl
    r = remote.Remote(url, url, TOKEN, deadline_at=time.time() + 60)
    r.serve("m/one", ["--crash"])
    with pytest.raises(remote.ServeFailed) as ei:
        r.wait_ready("m/one", poll=0.1)
    assert TOKEN not in str(ei.value) and "***" in str(ei.value)
    assert TOKEN not in json.dumps(r.status())


def test_create_opts_refuses_an_onstart_that_is_too_long(monkeypatch):
    monkeypatch.setattr(remote, "ctl_source", lambda: "".join(f"x{i} = {i * 7919}\n" for i in range(3000)))
    with pytest.raises(ValueError, match="onstart"):
        remote.create_opts("tok", ["a/b"])  # vast に作成を頼む前に止める


def test_minify_raises_when_the_syntax_tree_would_change():
    src = 'x = """\n    a\n"""\n'  # 複数行の文字列の中の字下げは変えてはいけない
    with pytest.raises(RuntimeError, match="AST"):
        remote.minify(src)
    assert remote.minify("if x:\n    y = 1\n") == "if x:\n y = 1\n"


def test_status_survives_disk_usage_failure(tmp_path, monkeypatch):
    src = remote.ctl_source()
    assert "disk_usage" in src
    import ast
    tree = ast.parse(src)
    # /status の disk_usage は try の中にある
    tries = [n for n in ast.walk(tree) if isinstance(n, ast.Try) and "disk_usage" in ast.unparse(n)]
    assert tries


def test_relay_check_against_the_control_server(ctl):
    from keihan_tools.gen import mass

    url, _ = ctl
    r = remote.Remote(url, url, TOKEN, deadline_at=time.time() + 60)
    r.serve("m/one", [])
    r.wait_ready("m/one", poll=0.1)
    assert mass.relay_check(url, TOKEN) == {"no_token": 401, "unknown_path": 404, "models": 200}
    with pytest.raises(RuntimeError, match="relay check failed"):
        mass.relay_check(url, "wrong-token")
