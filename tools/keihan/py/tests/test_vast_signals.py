# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""C1 の持ち越し: SIGTERM・SIGHUP・2 回目の Ctrl-C でも、session がインスタンスを破棄して台帳に記録してから終わる。

実際の信号を子プロセスに送る（vast.ai は呼ばない。偽のクライアントで、破棄したことをファイルに書く）。
"""
import json
import os
import signal
import subprocess
import sys
import textwrap
import threading
import time
from pathlib import Path

import pytest

from keihan_tools import vast

pytestmark = pytest.mark.skipif(os.name != "posix", reason="POSIX の信号を使う")

CHILD = textwrap.dedent("""
    import sys, time
    from pathlib import Path
    from keihan_tools import vast

    work = Path(sys.argv[1])
    vast.ORPHAN_WAIT_S = 0.0
    vast.DESTROY_WAIT_S = 0.0

    def wait_for(name):
        for _ in range(400):
            if (work / name).exists():
                return
            time.sleep(0.05)

    class Fake:
        def __init__(self):
            self.instances = []
        def list_instances(self):
            return list(self.instances)
        def find_offer(self, gpu, max_price, **kw):
            return {"id": 7, "dph_total": max_price}
        def create_instance(self, offer_id, image, label=None, **kw):
            self.instances.append({"id": 99, "label": label})
            return 99
        def instance_info(self, iid):
            return {}
        def billed_cost(self, iid):
            return 0.25
        def destroy_instance(self, iid):
            (work / "DESTROYING").write_text("1")
            wait_for("RELEASE")  # 後始末の途中で親が信号を送れるように止まる
            self.instances = [i for i in self.instances if i["id"] != iid]
            (work / "DESTROYED").write_text(str(iid))

    with vast.session("X", "img", 0.5, client=Fake(), ledger=work / "ledger.jsonl", est_hours=1):
        (work / "READY").write_text("1")
        time.sleep(30)
    (work / "BODY_FINISHED").write_text("1")
""")


def _wait(path: Path, timeout: float = 20.0) -> None:
    t = time.time() + timeout
    while not path.exists():
        if time.time() > t:
            raise AssertionError(f"timeout waiting for {path.name}")
        time.sleep(0.02)


def _start(tmp_path, release_now: bool):
    script = tmp_path / "child.py"
    script.write_text(CHILD, encoding="utf-8")
    if release_now:
        (tmp_path / "RELEASE").write_text("1")
    p = subprocess.Popen([sys.executable, str(script), str(tmp_path)], stdout=subprocess.PIPE,
                         stderr=subprocess.PIPE, text=True)
    try:
        _wait(tmp_path / "READY")
    except AssertionError:
        p.kill()
        raise AssertionError(p.communicate()[1])
    return p


def _finish(p, tmp_path):
    try:
        _, err = p.communicate(timeout=30)
    except subprocess.TimeoutExpired:
        p.kill()
        raise
    lines = [json.loads(x) for x in (tmp_path / "ledger.jsonl").read_text().splitlines()] \
        if (tmp_path / "ledger.jsonl").exists() else []
    return p.returncode, err, lines


def test_sigterm_in_body_destroys_and_records_then_exits_143(tmp_path):
    p = _start(tmp_path, release_now=True)
    p.send_signal(signal.SIGTERM)
    rc, err, lines = _finish(p, tmp_path)
    assert (tmp_path / "DESTROYED").read_text() == "99", err
    assert [(d["instance_id"], d["destroyed"], d["cost"]) for d in lines] == [(99, True, 0.25)]
    assert rc == 128 + signal.SIGTERM, err
    assert not (tmp_path / "BODY_FINISHED").exists()


def test_sighup_in_body_destroys_and_records(tmp_path):
    p = _start(tmp_path, release_now=True)
    p.send_signal(signal.SIGHUP)
    rc, err, lines = _finish(p, tmp_path)
    assert (tmp_path / "DESTROYED").exists(), err
    assert [d["destroyed"] for d in lines] == [True]
    assert rc == 128 + signal.SIGHUP, err


@pytest.mark.parametrize("first,later", [
    (signal.SIGINT, [signal.SIGINT, signal.SIGINT]),       # Ctrl-C を連打
    (signal.SIGINT, [signal.SIGTERM]),                     # Ctrl-C の後に kill
    (signal.SIGTERM, [signal.SIGTERM, signal.SIGINT]),     # kill の後に kill・Ctrl-C
])
def test_signals_during_cleanup_do_not_stop_the_destroy(tmp_path, first, later):
    p = _start(tmp_path, release_now=False)
    p.send_signal(first)
    _wait(tmp_path / "DESTROYING")  # 破棄の途中（ワーカーが destroy_instance の中で止まっている）
    for s in later:
        p.send_signal(s)
        time.sleep(0.2)
    assert p.poll() is None, "the process must not die while the instance is being destroyed"
    (tmp_path / "RELEASE").write_text("1")
    rc, err, lines = _finish(p, tmp_path)
    assert (tmp_path / "DESTROYED").read_text() == "99", err
    assert [(d["instance_id"], d["destroyed"]) for d in lines] == [(99, True)]
    if first == signal.SIGTERM:
        assert rc == 128 + signal.SIGTERM, err
    else:
        assert "KeyboardInterrupt" in err and rc != 0
    assert not (tmp_path / "BODY_FINISHED").exists()


class _Fake:
    def __init__(self):
        self.instances, self.destroyed = [], []

    def list_instances(self):
        return list(self.instances)

    def find_offer(self, gpu, max_price, **kw):
        return {"id": 7, "dph_total": max_price}

    def create_instance(self, offer_id, image, label=None, **kw):
        self.instances.append({"id": 5, "label": label})
        return 5

    def billed_cost(self, iid):
        return 0.1

    def destroy_instance(self, iid):
        self.destroyed.append(iid)
        self.instances = []


def test_handlers_are_restored_after_the_session(tmp_path, monkeypatch):
    monkeypatch.setattr(vast, "ORPHAN_WAIT_S", 0.0)
    before = {s: signal.getsignal(s) for s in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP)}
    c = _Fake()
    with vast.session("X", "img", 0.5, client=c, ledger=tmp_path / "l.jsonl", est_hours=1):
        assert signal.getsignal(signal.SIGTERM) is not before[signal.SIGTERM]
    assert {s: signal.getsignal(s) for s in before} == before
    assert c.destroyed == [5]


def test_session_in_a_worker_thread_does_not_touch_signal_handlers(tmp_path, monkeypatch):
    monkeypatch.setattr(vast, "ORPHAN_WAIT_S", 0.0)
    c, errors = _Fake(), []

    def body():
        try:
            with vast.session("X", "img", 0.5, client=c, ledger=tmp_path / "l.jsonl", est_hours=1):
                pass
        except BaseException as e:  # noqa: BLE001
            errors.append(e)

    t = threading.Thread(target=body)
    t.start()
    t.join()
    assert errors == [] and c.destroyed == [5]


SLOW_UNWIND = CHILD.replace(
    "    (work / \"READY\").write_text(\"1\")\n    time.sleep(30)\n",
    "    from concurrent.futures import ThreadPoolExecutor\n"
    "    with ThreadPoolExecutor(max_workers=1) as ex:  # run_mass open と同じ: 抜けるときに実行中の仕事を待つ\n"
    "        ex.submit(time.sleep, 25)\n"
    "        (work / \"READY\").write_text(\"1\")\n"
    "        time.sleep(30)\n",
)


@pytest.mark.parametrize("sig", [signal.SIGINT, signal.SIGTERM])
def test_first_signal_starts_destroy_without_waiting_for_the_body_to_unwind(tmp_path, sig):
    """N1: with の本体が抜けるのに時間がかかっても（ThreadPoolExecutor の終了待ち）、最初の信号ですぐ破棄が始まり、
    台帳に記録される。その後 SIGKILL されてもインスタンスは残らない。"""
    assert SLOW_UNWIND != CHILD
    script = tmp_path / "child.py"
    script.write_text(SLOW_UNWIND, encoding="utf-8")
    (tmp_path / "RELEASE").write_text("1")
    p = subprocess.Popen([sys.executable, str(script), str(tmp_path)], stdout=subprocess.PIPE,
                         stderr=subprocess.PIPE, text=True)
    try:
        _wait(tmp_path / "READY")
        p.send_signal(sig)
        _wait(tmp_path / "DESTROYED", timeout=8.0)  # 本体の終了待ち（25 秒）より前
        ledger = tmp_path / "ledger.jsonl"
        t = time.time() + 5
        while not (ledger.exists() and ledger.read_text().strip()) and time.time() < t:
            time.sleep(0.02)
        assert [json.loads(x)["destroyed"] for x in ledger.read_text().splitlines()] == [True]
    finally:
        p.kill()
        p.communicate()
