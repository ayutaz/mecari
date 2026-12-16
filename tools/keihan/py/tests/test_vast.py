# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
import json

import pytest

from keihan_tools import vast


class FakeClient:
    def __init__(self, fail_create=False, cost=1.5):
        self.created, self.destroyed, self.fail_create, self.cost = [], [], fail_create, cost
        self.instances = []
        self.destroy_fails = 0

    def find_offer(self, gpu, max_price):
        return {"id": 7, "dph_total": max_price}

    def create_instance(self, offer_id, image, label=None):
        if self.fail_create:
            raise RuntimeError("boom")
        self.created.append(offer_id)
        self.instances.append({"id": 99, "label": label})
        return 99

    def instance_info(self, iid):
        return {"id": iid, "public_ipaddr": "1.2.3.4", "ports": {}}

    def list_instances(self):
        return list(self.instances)

    def destroy_instance(self, iid):
        if self.destroy_fails > 0:
            self.destroy_fails -= 1
            raise RuntimeError("destroy api down")
        self.destroyed.append(iid)
        self.instances = [i for i in self.instances if i["id"] != iid]

    def billed_cost(self, iid):
        return self.cost


@pytest.fixture(autouse=True)
def fast(monkeypatch):
    monkeypatch.setattr(vast, "ORPHAN_WAIT_S", 0.0)
    monkeypatch.setattr(vast, "DESTROY_WAIT_S", 0.0)
    monkeypatch.setattr(vast, "_LEDGER_FAILED", set())  # プロセス内ラッチはテストごとに初期化


@pytest.fixture
def ledger(tmp_path):
    return tmp_path / "vast_costs.jsonl"


def made(c, iid=99, dph=0.5):
    """作成済みインスタンスを直接用意する（公開の単体 launch は廃止したため destroy 単体のテスト用）。"""
    c.created.append(7)
    c.instances.append({"id": iid})
    return vast.Instance(id=iid, dph=dph)


def run_session(c, ledger, **kw):
    with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, **kw):
        pass


def test_launch_refuses_over_budget(ledger):
    ledger.write_text(json.dumps({"instance_id": 1, "cost": 19.0}) + "\n")
    c = FakeClient()
    with pytest.raises(vast.BudgetExceeded):
        run_session(c, ledger, est_hours=4)
    assert c.created == []


def test_cost_so_far(ledger):
    assert vast.cost_so_far(ledger) == 0.0
    ledger.write_text('{"cost": 1.25}\n{"cost": 2.0}\n')
    assert vast.cost_so_far(ledger) == 3.25


def test_launch_ok_and_destroy_records_cost(ledger):
    c = FakeClient(cost=1.5)
    inst = made(c)
    assert inst.id == 99
    vast.destroy(inst, client=c, ledger=ledger)
    assert c.destroyed == [99]
    assert vast.cost_so_far(ledger) == 1.5


def test_session_destroys_on_exception(ledger):
    c = FakeClient()
    with pytest.raises(ValueError):
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            raise ValueError("work failed")
    assert c.destroyed == [99]
    assert vast.cost_so_far(ledger) == 1.5


def test_session_destroys_on_normal_exit(ledger):
    c = FakeClient()
    with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1) as inst:
        assert inst.id == 99
    assert c.destroyed == [99]


def test_destroy_even_if_cost_lookup_fails(ledger):
    c = FakeClient()

    def boom(iid):
        raise RuntimeError("api")

    c.billed_cost = boom
    inst = made(c)
    vast.destroy(inst, client=c, ledger=ledger)
    assert c.destroyed == [99]
    # unknown cost is booked at the pessimistic estimate, never silently zero
    assert vast.cost_so_far(ledger) == 0.5


def test_failed_create_leaves_nothing(ledger):
    c = FakeClient(fail_create=True)
    with pytest.raises(RuntimeError):
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            pass
    assert c.destroyed == []


# --- fix round 1 ---
def test_destroy_failure_still_records_and_raises(ledger):
    c = FakeClient(cost=2.0)
    inst = made(c)
    c.destroy_fails = 99
    with pytest.raises(vast.DestroyFailed, match="99"):
        vast.destroy(inst, client=c, ledger=ledger, sleep=lambda s: None)
    rows = [json.loads(x) for x in ledger.read_text().splitlines()]
    assert len(rows) == 1 and rows[0]["cost"] == 2.0 and rows[0]["destroyed"] is False


def test_destroy_retries_then_succeeds(ledger):
    c = FakeClient()
    inst = made(c)
    c.destroy_fails = 2
    vast.destroy(inst, client=c, ledger=ledger, sleep=lambda s: None)
    assert c.destroyed == [99]
    assert json.loads(ledger.read_text().splitlines()[0])["destroyed"] is True


def test_interrupt_during_cost_lookup_still_destroys_and_records(ledger):
    c = FakeClient()
    inst = made(c)

    def ki(iid):
        raise KeyboardInterrupt

    c.billed_cost = ki
    with pytest.raises(KeyboardInterrupt):
        vast.destroy(inst, client=c, ledger=ledger, sleep=lambda s: None)
    assert c.destroyed == [99]
    assert vast.cost_so_far(ledger) > 0


def test_launch_refuses_when_instance_remains(ledger):
    c = FakeClient()
    c.instances = [{"id": 555}]
    with pytest.raises(RuntimeError, match="555"):
        run_session(c, ledger, est_hours=1)
    assert c.created == []


def test_create_failure_destroys_orphan(ledger):
    c = FakeClient()

    def create(offer_id, image, label=None):
        c.instances.append({"id": 321, "label": label})  # server-side created, but response lost
        raise TimeoutError("response lost")

    c.create_instance = create
    with pytest.raises(TimeoutError):
        run_session(c, ledger, est_hours=1)
    assert c.destroyed == [321]
    assert json.loads(ledger.read_text().splitlines()[0])["instance_id"] == 321


def test_deadline_capped_by_remaining_budget(ledger):
    ledger.write_text(json.dumps({"cost": 18.0}) + "\n")
    # remaining 2.0 at 0.5/h = 4h cap even if est_hours were larger
    assert vast.deadline_seconds(0.5, 10.0, ledger) == 4 * 3600 * 0.9 - vast.SAFETY_MARGIN_S
    assert vast.deadline_seconds(0.5, 1.0, ledger) == 3600 - vast.SAFETY_MARGIN_S
    assert vast.deadline_seconds(0.5, 0.0, ledger) == 0


# --- fix round 2 ---
def test_interrupt_during_destroy_call_keeps_retrying(ledger):
    c = FakeClient()
    inst = made(c)
    real = c.destroy_instance
    calls = []

    def flaky(iid):
        calls.append(iid)
        if len(calls) == 1:
            raise KeyboardInterrupt
        real(iid)

    c.destroy_instance = flaky
    with pytest.raises(KeyboardInterrupt):
        vast.destroy(inst, client=c, ledger=ledger, sleep=lambda s: None)
    assert c.destroyed == [99] and len(calls) == 2
    assert json.loads(ledger.read_text().splitlines()[0])["destroyed"] is True


def test_orphan_recovery_only_touches_own_label(ledger):
    c = FakeClient()

    def create(offer_id, image, label=None):
        c.instances.append({"id": 321, "label": label})
        c.instances.append({"id": 888, "label": "someone-else"})
        raise TimeoutError("lost")

    c.create_instance = create
    with pytest.raises(TimeoutError):
        run_session(c, ledger, est_hours=1)
    assert c.destroyed == [321]


def test_orphan_refetch_failure_is_loud(ledger):
    c = FakeClient()
    state = {"n": 0}

    def create(offer_id, image, label=None):
        raise TimeoutError("lost")

    def lst():
        state["n"] += 1
        if state["n"] > 1:  # first call is the pre-launch check
            raise ConnectionError("api down")
        return []

    c.create_instance = create
    c.list_instances = lst
    with pytest.raises(RuntimeError, match="possible orphan"):
        run_session(c, ledger, est_hours=1, sleep=lambda s: None)
    assert state["n"] >= 3  # retried


def test_deadline_has_margin_and_zero_floor(ledger):
    assert vast.deadline_seconds(1.0, 1.0, ledger) == 3600 - vast.SAFETY_MARGIN_S
    assert vast.deadline_seconds(1.0, 0.01, ledger) == 0  # shorter than margin


def test_chat_timeout_capped_by_deadline():
    import time

    from keihan_tools.gen.vllm_runner import chat

    seen = {}

    class R:
        def raise_for_status(self): pass
        def json(self): return {"choices": [{"message": {"content": "x"}}]}

    def post(url, json, timeout):
        seen["t"] = timeout
        return R()

    chat("http://h", "m", "t", post=post, deadline_at=time.time() + 30)
    assert sum(seen["t"]) <= 30


# --- fix round 3 (worker-thread design) ---
def rows(ledger):
    return [json.loads(x) for x in ledger.read_text().splitlines()]


def test_interrupt_right_after_launch_destroys_once(ledger, monkeypatch):
    calls = {"n": 0}
    real = vast.deadline_seconds

    def kb(*a, **k):
        calls["n"] += 1
        if calls["n"] == 2:  # 1st = pre-create check, 2nd = hand-off after create
            raise KeyboardInterrupt
        return real(*a, **k)

    monkeypatch.setattr(vast, "deadline_seconds", kb)
    c = FakeClient()
    with pytest.raises(KeyboardInterrupt):
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            pass
    assert c.destroyed == [99]
    assert len(rows(ledger)) == 1


def test_exception_after_create_runs_orphan_recovery(ledger, monkeypatch):
    calls = {"n": 0}
    real = vast.deadline_seconds

    def boom(*a, **k):
        calls["n"] += 1
        if calls["n"] == 2:
            raise RuntimeError("post-create failure")
        return real(*a, **k)

    monkeypatch.setattr(vast, "deadline_seconds", boom)
    c = FakeClient()
    with pytest.raises(RuntimeError, match="post-create"):
        run_session(c, ledger, est_hours=1)
    assert c.destroyed == [99] and len(rows(ledger)) == 1


def test_interrupt_during_join_still_destroys_and_records_once(ledger, monkeypatch):
    orig = vast._Reaper.join
    state = {"n": 0}

    def join(self, timeout=None):
        state["n"] += 1
        if state["n"] == 1:
            raise KeyboardInterrupt
        return orig(self, timeout)

    monkeypatch.setattr(vast._Reaper, "join", join)
    c = FakeClient()
    with pytest.raises(KeyboardInterrupt):
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            pass
    assert c.destroyed == [99]
    assert len(rows(ledger)) == 1


def test_deadline_destroys_while_main_runs_and_raises(ledger, monkeypatch):
    import time

    monkeypatch.setattr(vast, "deadline_seconds", lambda *a, **k: 0.2)
    c = FakeClient()
    with pytest.raises(vast.BudgetExceeded):
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1) as inst:
            t0 = time.time()
            while not c.destroyed and time.time() - t0 < 5:
                time.sleep(0.01)
            assert c.destroyed == [99]  # destroyed while the body is still running
            assert inst.deadline_at is not None
    assert len(rows(ledger)) == 1


def test_deadline_zero_refuses_before_create(ledger, monkeypatch):
    monkeypatch.setattr(vast, "deadline_seconds", lambda *a, **k: 0.0)
    c = FakeClient()
    with pytest.raises(vast.BudgetExceeded):
        run_session(c, ledger, est_hours=1)
    assert c.created == []


def test_no_double_record_on_normal_exit(ledger):
    c = FakeClient()
    with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
        pass
    assert c.destroyed == [99] and len(rows(ledger)) == 1


def test_destroy_failure_in_worker_raises_destroyfailed(ledger):
    c = FakeClient()
    c.destroy_fails = 99
    with pytest.raises(vast.DestroyFailed, match="99"):
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            pass
    r = rows(ledger)
    assert len(r) == 1 and r[0]["destroyed"] is False


def test_session_works_from_non_main_thread(ledger):
    import threading

    c = FakeClient()
    out = []

    def run():
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            out.append(1)

    t = threading.Thread(target=run)
    t.start()
    t.join()
    assert out == [1] and c.destroyed == [99]


def test_orphan_zero_matches_notes_possible_orphan(ledger):
    c = FakeClient(fail_create=True)
    with pytest.raises(RuntimeError, match="boom") as ei:
        run_session(c, ledger, est_hours=1)
    assert any("possible orphan" in n for n in ei.value.__notes__)


def test_ledger_broken_line_refuses(ledger):
    ledger.write_text('{"cost": 1.0}\n{"cost": 2.\n')
    with pytest.raises(vast.LedgerError):
        vast.cost_so_far(ledger)
    with pytest.raises(vast.LedgerError):
        run_session(FakeClient(), ledger, est_hours=1)


def test_record_single_write_and_fsync(ledger, monkeypatch):
    import os

    writes, syncs = [], []
    ow, of = os.write, os.fsync
    monkeypatch.setattr(os, "write", lambda fd, b: (writes.append(b), ow(fd, b))[1])
    monkeypatch.setattr(os, "fsync", lambda fd: (syncs.append(fd), of(fd))[1])
    vast._record(ledger, 5, 1.0)
    assert len(writes) == 1 and writes[0].endswith(b"\n") and len(syncs) == 1


def test_deadline_at_reaches_chat_through_generate(monkeypatch):
    import time

    from keihan_tools.gen import vllm_runner
    from keihan_tools.gen import generate
    from keihan_tools.gen.prompts import Prompt

    seen = {}

    class R:
        def raise_for_status(self): pass
        def json(self): return {"choices": [{"message": {"content": "x"}}]}

    def post(url, json, timeout):
        seen["t"] = timeout
        return R()

    monkeypatch.setattr("requests.post", post)
    generate("gemma-4", Prompt(id="p"), 1, base_url="http://h", deadline_at=time.time() + 20)
    assert sum(seen["t"]) <= 20
    seen.clear()
    with pytest.raises(vast.BudgetExceeded):
        generate("gemma-4", Prompt(id="p"), 1, base_url="http://h", deadline_at=time.time() - 1)
    assert seen == {}


# --- fix round 4 (single owner per instance id, ledger failure, worker-side recovery) ---
class GoneClient(FakeClient):
    """実 API 相当: 破棄済み id の再破棄は 404。"""

    def destroy_instance(self, iid):
        if iid in self.destroyed:
            raise RuntimeError("404 not found")
        super().destroy_instance(iid)


def assert_single_owner(c, ledger):
    """作った分だけ・ちょうど 1 回ずつ破棄し、台帳も同じ id をちょうど 1 回ずつ。"""
    recorded = [x["instance_id"] for x in rows(ledger)] if ledger.exists() else []
    assert c.destroyed == [99] * len(c.created)
    assert recorded == c.destroyed
    assert all(x["destroyed"] for x in rows(ledger)) if ledger.exists() else True


@pytest.mark.parametrize("when", ["before", "after"])
def test_interrupt_around_reaper_start_has_single_owner(ledger, monkeypatch, when):
    orig = vast._Reaper.start
    state = {"n": 0}

    def start(self):
        state["n"] += 1
        if when == "after" or state["n"] > 1:
            orig(self)
        if state["n"] == 1:
            raise KeyboardInterrupt

    monkeypatch.setattr(vast._Reaper, "start", start)
    c = GoneClient()
    with pytest.raises(KeyboardInterrupt):
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            pass
    assert_single_owner(c, ledger)


@pytest.mark.parametrize("when", ["before", "after"])
def test_interrupt_around_adopt_has_single_owner(ledger, monkeypatch, when):
    orig = vast._Reaper.adopt

    def adopt(self, inst):
        if when == "after":
            orig(self, inst)
        raise KeyboardInterrupt

    monkeypatch.setattr(vast._Reaper, "adopt", adopt)
    c = GoneClient()
    with pytest.raises(KeyboardInterrupt):
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            pass
    assert c.created == [7]
    assert_single_owner(c, ledger)


def _failing_record(*a, **k):
    raise OSError("disk full")


def _printed_line(err):
    return json.loads([ln for ln in err.splitlines() if ln.startswith("{")][0])


def test_worker_ledger_failure_after_destroy_shows_exact_line(ledger, monkeypatch, capsys):
    monkeypatch.setattr(vast, "_record", _failing_record)
    c = FakeClient(cost=1.5)
    with pytest.raises(vast.LedgerError) as ei:
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            pass
    assert c.destroyed == [99]
    assert isinstance(ei.value.__cause__, OSError)
    line = _printed_line(capsys.readouterr().err)
    assert line["instance_id"] == 99 and line["cost"] == 1.5 and line["destroyed"] is True
    assert '"cost": 1.5' in str(ei.value)


def test_worker_ledger_failure_keeps_destroyfailed_priority(ledger, monkeypatch, capsys):
    monkeypatch.setattr(vast, "_record", _failing_record)
    c = FakeClient(cost=2.0)
    c.destroy_fails = 99
    with pytest.raises(vast.DestroyFailed, match="99") as ei:
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            pass
    assert isinstance(ei.value.__cause__, OSError)
    line = _printed_line(capsys.readouterr().err)
    assert line["instance_id"] == 99 and line["cost"] == 2.0 and line["destroyed"] is False


def test_orphan_recovery_destroys_on_worker_and_survives_interrupt(ledger, monkeypatch):
    import threading

    c = FakeClient()
    on_main = []
    real = c.destroy_instance

    def d(iid):
        on_main.append(threading.current_thread() is threading.main_thread())
        real(iid)

    def create(offer_id, image, label=None):
        c.instances.append({"id": 321, "label": label})
        raise TimeoutError("lost")

    c.destroy_instance = d
    c.create_instance = create
    orig = vast._Reaper.join
    state = {"n": 0}

    def join(self, timeout=None):
        state["n"] += 1
        if state["n"] == 1:
            raise KeyboardInterrupt
        return orig(self, timeout)

    monkeypatch.setattr(vast._Reaper, "join", join)
    with pytest.raises(KeyboardInterrupt) as ei:
        run_session(c, ledger, est_hours=1)
    assert c.destroyed == [321] and on_main == [False]
    assert [x["instance_id"] for x in rows(ledger)] == [321]
    assert isinstance(ei.value.__context__, TimeoutError)


@pytest.mark.parametrize("kind", ["error", "deadline"])
def test_interrupt_during_join_is_noted_when_worker_raises(ledger, monkeypatch, kind):
    import time

    orig = vast._Reaper.join
    state = {"n": 0}

    def join(self, timeout=None):
        state["n"] += 1
        if state["n"] == 1:
            raise KeyboardInterrupt
        return orig(self, timeout)

    monkeypatch.setattr(vast._Reaper, "join", join)
    c = FakeClient()

    def slow_cost(iid):  # keep the worker busy so main really has to join it
        time.sleep(0.3)
        return 1.5

    c.billed_cost = slow_cost
    if kind == "error":
        c.destroy_fails = 99
        expected = vast.DestroyFailed
    else:
        monkeypatch.setattr(vast, "deadline_seconds", lambda *a, **k: 0.1)
        expected = vast.BudgetExceeded
    with pytest.raises(expected) as ei:
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1) as inst:
            if kind == "deadline":
                while time.time() < inst.deadline_at + 0.1:
                    time.sleep(0.01)
    assert any("KeyboardInterrupt" in n for n in getattr(ei.value, "__notes__", []))
    assert len(rows(ledger)) == 1


def test_record_loops_on_short_write(ledger, monkeypatch):
    import os

    ow = os.write
    calls = []

    def w(fd, b):
        calls.append(len(b))
        return ow(fd, bytes(b)[:5]) if len(calls) == 1 else ow(fd, b)

    monkeypatch.setattr(os, "write", w)
    vast._record(ledger, 5, 1.0)
    assert len(calls) == 2 and rows(ledger)[0]["instance_id"] == 5


def test_record_raises_when_nothing_written(ledger, monkeypatch):
    import os

    monkeypatch.setattr(os, "write", lambda fd, b: 0)
    with pytest.raises(OSError):
        vast._record(ledger, 5, 1.0)


def test_chat_connect_plus_read_timeout_within_remaining():
    import time

    from keihan_tools.gen.vllm_runner import chat

    seen = {}

    class R:
        def raise_for_status(self): pass
        def json(self): return {"choices": [{"message": {"content": "x"}}]}

    def post(url, json, timeout):
        seen["t"] = timeout
        return R()

    chat("http://h", "m", "t", post=post, deadline_at=time.time() + 30)
    connect, read = seen["t"]
    assert 0 < connect <= 10 and read > 0 and connect + read <= 30
    chat("http://h", "m", "t", post=post, deadline_at=time.time() + 0.05)
    assert min(seen["t"]) >= 0.1  # floor only while time remains
    chat("http://h", "m", "t", post=post, timeout=5, deadline_at=time.time() + 600)
    assert sum(seen["t"]) <= 5


def test_worker_reaps_when_owner_thread_ends_without_settling(ledger):
    import threading

    c = FakeClient()
    box = {}

    def run():  # owner adopts an instance and vanishes without calling _settle
        w = vast._Reaper(c, ledger, lambda s: None)
        w.start()
        vast._create(w, "RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1)
        box["w"] = w

    t = threading.Thread(target=run)
    t.start()
    t.join()
    box["w"].join(5)
    assert not box["w"].is_alive()
    assert c.destroyed == [99] and [x["instance_id"] for x in rows(ledger)] == [99]


# --- fix round 5 ---
def test_no_public_standalone_launch():
    # 単体 launch は成功後の join 中断で inst が返らず課金が残る経路があったため廃止。入口は session のみ。
    assert not hasattr(vast, "launch")


def test_interrupt_right_after_create_returns_in_session(ledger, monkeypatch):
    orig = vast._create

    def create_then_ki(*a, **k):
        orig(*a, **k)
        raise KeyboardInterrupt  # 作成完了〜呼び出し元へ値が届く前

    monkeypatch.setattr(vast, "_create", create_then_ki)
    c = GoneClient()
    with pytest.raises(KeyboardInterrupt):
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            pass
    assert c.created == [7]
    assert_single_owner(c, ledger)


def test_adopted_instance_still_listed_is_not_recovered_twice(ledger, monkeypatch):
    orig = vast._Reaper.adopt

    def adopt_then_ki(self, inst):
        orig(self, inst)
        raise KeyboardInterrupt  # recover がまだ立っている状態

    monkeypatch.setattr(vast._Reaper, "adopt", adopt_then_ki)
    c = FakeClient()  # 破棄に失敗した id は一覧に残り続ける
    c.destroy_fails = 99
    calls = []
    real = c.destroy_instance

    def counting(iid):
        calls.append(iid)
        real(iid)

    c.destroy_instance = counting
    with pytest.raises(vast.DestroyFailed, match="99"):
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            pass
    assert any(i["id"] == 99 for i in c.instances)  # still listed during recovery
    assert calls == [99, 99, 99]  # one destroy() (3 retries), not a second one from recovery
    assert [x["instance_id"] for x in rows(ledger)] == [99]


def test_ledger_failure_leaves_pending_marker_that_blocks_launch(ledger, monkeypatch, capsys):
    real_record = vast._record
    monkeypatch.setattr(vast, "_record", _failing_record)
    c = FakeClient(cost=1.5)
    with pytest.raises(vast.LedgerError):
        with vast.session("RTX_4090", "img", 0.5, client=c, ledger=ledger, est_hours=1):
            pass
    marker = ledger.with_name(ledger.name + ".PENDING")
    assert marker.exists()
    pending = json.loads(marker.read_text().strip())
    assert pending["instance_id"] == 99 and pending["cost"] == 1.5
    monkeypatch.setattr(vast, "_record", real_record)
    # until a human reconciles, every budget check refuses (no undercounted launches)
    with pytest.raises(vast.LedgerError, match="PENDING") as ei:
        vast.cost_so_far(ledger)
    assert "delete" in str(ei.value)
    c2 = FakeClient()
    with pytest.raises(vast.LedgerError):
        run_session(c2, ledger, est_hours=1)
    assert c2.created == []
    # documented recovery: append the pending line(s) to the ledger, then delete the marker
    with ledger.open("a") as f:
        f.write(marker.read_text())
    marker.unlink()
    assert vast.cost_so_far(ledger) == 1.5


# --- C2 step 0 ---
def test_unwritable_ledger_and_marker_latch_blocks_next_session(ledger, monkeypatch, capsys):
    ledger.write_text(json.dumps({"instance_id": 1, "cost": 17.0}) + "\n")
    real_record, real_append = vast._record, vast._append_line

    def enospc(*a, **k):
        raise OSError(28, "No space left on device")

    monkeypatch.setattr(vast, "_record", enospc)
    monkeypatch.setattr(vast, "_append_line", enospc)
    c = FakeClient(cost=2.9)
    with pytest.raises(vast.LedgerError):
        with vast.session("RTX_4090", "img", 0.1, client=c, ledger=ledger, est_hours=1):
            pass
    assert c.destroyed == [99]
    assert not vast.pending_marker(ledger).exists()
    # the disk recovers, but the process must not trust the (undercounted) ledger any more
    monkeypatch.setattr(vast, "_record", real_record)
    monkeypatch.setattr(vast, "_append_line", real_append)
    assert vast.cost_so_far(ledger) == 17.0  # undercounted: 2.9 is missing
    c2 = FakeClient()
    with pytest.raises(vast.LedgerError, match="restart") as ei:
        run_session(c2, ledger, est_hours=1)
    assert c2.created == []
    assert "by hand" in str(ei.value)


def _fail_writes_for(monkeypatch, target):
    """target 台帳（とその PENDING マーカー）への書き込みだけ失敗させ、ラッチ以外の防御を外す。"""
    import os

    real_record, real_append = vast._record, vast._append_line
    bad = {os.path.realpath(target), os.path.realpath(vast.pending_marker(target))}

    def record(ledger, *a, **k):
        if os.path.realpath(ledger) in bad:
            raise OSError(28, "No space left on device")
        return real_record(ledger, *a, **k)

    def append(path, line):
        if os.path.realpath(path) in bad:
            raise OSError(28, "No space left on device")
        return real_append(path, line)

    monkeypatch.setattr(vast, "_record", record)
    monkeypatch.setattr(vast, "_append_line", append)


def test_latch_is_per_ledger_path(ledger, tmp_path, monkeypatch):
    _fail_writes_for(monkeypatch, ledger)
    with pytest.raises(vast.LedgerError):
        run_session(FakeClient(), ledger, est_hours=1)
    assert not vast.pending_marker(ledger).exists()  # only the latch protects this ledger now
    # (a) the failed ledger stays refused (latch still in place, nothing reset)
    c1 = FakeClient()
    with pytest.raises(vast.LedgerError, match="restart"):
        run_session(c1, ledger, est_hours=1)
    assert c1.created == []
    # (b) a different ledger can still launch
    other = tmp_path / "other" / "vast_costs.jsonl"
    c2 = FakeClient()
    run_session(c2, other, est_hours=1)
    assert c2.destroyed == [99]


def test_latch_catches_symlink_alias_of_failed_ledger(tmp_path, monkeypatch):
    real_dir = tmp_path / "real"
    real_dir.mkdir()
    alias_dir = tmp_path / "alias"
    alias_dir.symlink_to(real_dir, target_is_directory=True)
    real, alias = real_dir / "vast_costs.jsonl", alias_dir / "vast_costs.jsonl"
    _fail_writes_for(monkeypatch, real)
    with pytest.raises(vast.LedgerError):
        run_session(FakeClient(), alias, est_hours=1)  # fails through the alias
    assert not vast.pending_marker(real).exists()
    c = FakeClient()
    with pytest.raises(vast.LedgerError, match="restart"):
        run_session(c, real, est_hours=1)  # same file via its real path
    assert c.created == []


def test_latch_survives_cwd_change_for_relative_ledger(tmp_path, monkeypatch):
    from pathlib import Path

    work = tmp_path / "work"
    work.mkdir()
    monkeypatch.chdir(work)
    _fail_writes_for(monkeypatch, work / "vast_costs.jsonl")
    with pytest.raises(vast.LedgerError):
        run_session(FakeClient(), Path("vast_costs.jsonl"), est_hours=1)
    monkeypatch.chdir(tmp_path)
    c = FakeClient()
    with pytest.raises(vast.LedgerError, match="restart"):
        run_session(c, work / "vast_costs.jsonl", est_hours=1)
    assert c.created == []


def test_pending_marker_recovery_steps_are_executable_in_order(ledger):
    marker = vast.pending_marker(ledger)
    marker.write_text(json.dumps({"instance_id": 5, "cost": 1.0, "ts": 1.0}) + "\n")
    with pytest.raises(vast.LedgerError) as ei:
        vast.cost_so_far(ledger)
    msg = str(ei.value)
    # append only missing lines -> delete marker -> verify with cost_so_far() (verify needs the marker gone)
    i_append, i_delete, i_verify = msg.index("append"), msg.index("delete"), msg.index("cost_so_far()")
    assert i_append < i_delete < i_verify
    assert "instance_id" in msg and "ts" in msg and "not already" in msg


def test_interrupt_note_says_cleanup_failed_when_worker_failed(ledger, monkeypatch):
    import time

    orig = vast._Reaper.join
    state = {"n": 0}

    def join(self, timeout=None):
        state["n"] += 1
        if state["n"] == 1:
            raise KeyboardInterrupt
        return orig(self, timeout)

    monkeypatch.setattr(vast._Reaper, "join", join)
    c = FakeClient()

    def slow_cost(iid):
        time.sleep(0.3)
        return 1.5

    c.billed_cost = slow_cost
    c.destroy_fails = 99
    with pytest.raises(vast.DestroyFailed) as ei:
        run_session(c, ledger, est_hours=1)
    notes = " ".join(getattr(ei.value, "__notes__", []))
    assert "KeyboardInterrupt" in notes and "FAILED" in notes and "cleanup completed" not in notes


def test_interrupt_note_says_destroyed_when_only_ledger_failed(ledger, monkeypatch):
    import time

    orig = vast._Reaper.join
    state = {"n": 0}

    def join(self, timeout=None):
        state["n"] += 1
        if state["n"] == 1:
            raise KeyboardInterrupt
        return orig(self, timeout)

    monkeypatch.setattr(vast._Reaper, "join", join)
    monkeypatch.setattr(vast, "_record", _failing_record)
    c = FakeClient()

    def slow_cost(iid):
        time.sleep(0.3)
        return 1.5

    c.billed_cost = slow_cost
    with pytest.raises(vast.LedgerError) as ei:
        run_session(c, ledger, est_hours=1)
    assert c.destroyed == [99]
    notes = " ".join(getattr(ei.value, "__notes__", []))
    assert "instance destroyed" in notes and "ledger NOT updated" in notes
    assert "may still be billing" not in notes


def test_reaper_prefers_destroy_failure_over_ledger_error(ledger, monkeypatch):
    monkeypatch.setattr(vast, "_record", _failing_record)
    c = FakeClient()
    c.instances = [{"id": 99, "label": "x"}, {"id": 321, "label": "keihan-t"}]
    real = c.destroy_instance

    def d(iid):
        if iid == 321:
            raise RuntimeError("api down")
        real(iid)

    c.destroy_instance = d
    w = vast._Reaper(c, ledger, lambda s: None)
    w.inst = vast.Instance(id=99, dph=0.5)  # destroyed OK, ledger write fails -> LedgerError
    w.recover = (set(), "keihan-t", 0.5)  # orphan 321 cannot be destroyed -> DestroyFailed
    w._reap()
    assert isinstance(w.error, vast.DestroyFailed) and "321" in str(w.error)
    assert any("LedgerError" in n for n in w.error.__notes__)
