# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""学習用の制御サーバ（vast インスタンス上で動く）を手元で実プロセスとして起動して確かめる。"""
import base64
import gzip
import hashlib
import json
import os
import socket
import subprocess
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

import pytest

from keihan_tools import train_ctl
from keihan_tools.train_remote import TrainRemote, onstart_script

TOKEN = "t0k3n-for-tests-0123456789"


def _free_port():
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port


@pytest.fixture
def server(tmp_path):
    port = _free_port()
    work = tmp_path / "w"
    env = dict(os.environ, KEIHAN_TOKEN=TOKEN, KEIHAN_CTL_PORT=str(port), KEIHAN_WORK=str(work))
    p = subprocess.Popen([sys.executable, train_ctl.__file__], env=env, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT)
    url = f"http://127.0.0.1:{port}"
    for _ in range(100):
        try:
            urllib.request.urlopen(url + "/status", timeout=1)
        except urllib.error.HTTPError:
            break  # 401 = 起動済み
        except OSError:
            time.sleep(0.05)
    yield url, work
    p.terminate()
    p.wait(5)


def _get(url, token=None):
    req = urllib.request.Request(url, headers={"Authorization": f"Bearer {token}"} if token else {})
    return urllib.request.urlopen(req, timeout=5)


def test_requires_token(server):
    url, _ = server
    with pytest.raises(urllib.error.HTTPError) as e:
        _get(url + "/status")
    assert e.value.code == 401
    with pytest.raises(urllib.error.HTTPError) as e:
        _get(url + "/status", "wrong")
    assert e.value.code == 401
    assert json.load(_get(url + "/status", TOKEN))["phase"] == "idle"


def test_upload_download_roundtrip_with_hash(server, tmp_path):
    url, work = server
    r = TrainRemote(url, TOKEN, deadline_at=None)
    src = tmp_path / "blob.bin"
    data = os.urandom(300_000)
    src.write_bytes(data)
    r.put(src, "blob.bin")
    assert (work / "blob.bin").read_bytes() == data
    assert r.status()["files"]["blob.bin"] == len(data)
    dst = tmp_path / "back.bin"
    r.get("blob.bin", dst, sha256=hashlib.sha256(data).hexdigest())
    assert dst.read_bytes() == data


def test_download_hash_mismatch_raises(server, tmp_path):
    url, _ = server
    r = TrainRemote(url, TOKEN, deadline_at=None)
    src = tmp_path / "a.txt"
    src.write_text("abc")
    r.put(src, "a.txt")
    with pytest.raises(RuntimeError, match="sha256"):
        r.get("a.txt", tmp_path / "b.txt", sha256="0" * 64)


def test_rejects_bad_names(server):
    url, _ = server
    for name in ("../x", ".hidden", "a/b"):
        req = urllib.request.Request(f"{url}/files/{name}", data=b"x", method="PUT",
                                     headers={"Authorization": f"Bearer {TOKEN}"})
        with pytest.raises(urllib.error.HTTPError) as e:
            urllib.request.urlopen(req, timeout=5)
        assert e.value.code in (400, 404)


def test_run_script_reports_rc_and_log(server, tmp_path):
    url, work = server
    r = TrainRemote(url, TOKEN, deadline_at=None)
    s = tmp_path / "job.sh"
    s.write_text("echo hello-from-job\necho out > result.txt\nsleep 0.5\nexit 3\n")
    r.put(s, "job.sh")
    r.run("job.sh")
    with pytest.raises(urllib.error.HTTPError) as e:  # 実行中は 2 本目を受けない
        r.run("job.sh")
    assert e.value.code == 409
    st = r.wait_done(poll=0.1, max_wait=10)
    assert st["phase"] == "done" and st["rc"] == 3
    assert "hello-from-job" in st["log_tail"]
    assert (work / "result.txt").read_text().strip() == "out"


def test_wait_done_respects_deadline(server, tmp_path):
    url, _ = server
    s = tmp_path / "slow.sh"
    s.write_text("sleep 5\n")
    r = TrainRemote(url, TOKEN, deadline_at=time.time() + 0.5)
    r.put(s, "slow.sh")
    r.run("slow.sh")
    from keihan_tools.train_remote import DeadlineReached
    with pytest.raises(DeadlineReached):
        r.wait_done(poll=0.1)


def test_onstart_embeds_the_server_and_fits():
    o = onstart_script(TOKEN)
    assert len(o) < 4000
    assert f"KEIHAN_TOKEN={TOKEN}" in o
    b64 = o.split("echo ", 1)[1].split(" |", 1)[0]
    src = gzip.decompress(base64.b64decode(b64)).decode()
    assert "def main" in src and "/files/" in src
    compile(src, "ctl", "exec")
