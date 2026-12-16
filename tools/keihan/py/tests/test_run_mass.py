# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""C2 Step 3 の実行部: 関門の記録、計画、Codex・vast での量産、まとめ、費用の上限。"""
import json
import re
import time
from contextlib import contextmanager

import pytest

from keihan_tools import vast
from keihan_tools.gen import mass, run_mass
from keihan_tools.gen.remote import ServeFailed


def write_pilot(d, gen, rows):
    p = d / "pilot" / f"{gen}.jsonl"
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text("".join(json.dumps(r, ensure_ascii=False) + "\n" for r in rows), encoding="utf-8")


def pr(task, text, inp=None):
    return {"text": text, "source": "x", "generator": "x", "prompt_id": "p", "created_at": "t",
            "meta": {"task": task, "index": 0, "input": inp, "lines_returned": 1}}


def test_run_gate_writes_numbers_and_passing_list(tmp_path):
    write_pilot(tmp_path, "codex", [pr("convert", "行かへん。", "行かない。"), pr("free", "ほんまやねん。")])
    write_pilot(tmp_path, "gemma-4", [pr("convert", "行かない。", "行かない。"), pr("free", "ほんまです。")])
    doc = run_mass.run_gate(tmp_path, generators=["codex", "gemma-4"])
    saved = json.loads((tmp_path / "gate.json").read_text(encoding="utf-8"))
    assert saved == doc
    assert doc["passing"] == ["codex"] and doc["thresholds"] == mass.GATE
    assert doc["generators"]["gemma-4"]["status"] == "fail" and doc["generators"]["codex"]["copy_rate"] == 0.0
    assert doc["markers"] == list(mass.MARKERS) and doc["user_evaluated"] is False


def test_step3_cost_check_counts_phase_and_total(tmp_path):
    led = tmp_path / "l.jsonl"
    led.write_text(json.dumps({"instance_id": 1, "cost": 0.7958, "ts": run_mass.STEP3_START - 100}) + "\n"
                   + json.dumps({"instance_id": 2, "cost": 2.0, "ts": run_mass.STEP3_START + 100}) + "\n")
    assert run_mass.step3_check(1.5, 3.5, ledger=led) == pytest.approx(2.0 + 5.25)  # 段階 7.25 <= 10
    with pytest.raises(SystemExit):
        run_mass.step3_check(1.5, 6.0, ledger=led)  # 段階 2.0 + 9.0 > 10
    led.write_text(json.dumps({"instance_id": 1, "cost": 15.0, "ts": run_mass.STEP3_START - 100}) + "\n")
    with pytest.raises(SystemExit):
        run_mass.step3_check(1.5, 4.0, ledger=led)  # 全体 15 + 6 > 20（段階は 6 <= 10 でも止める）


def test_make_plan_is_saved_and_not_silently_changed(tmp_path):
    srcs = [{"id": f"s{i}", "text": f"文{i}。"} for i in range(40)]
    p = run_mass.make_plan(["codex", "gemma-4"], srcs, n_free=20, path=tmp_path / "plan.json")
    assert json.loads((tmp_path / "plan.json").read_text(encoding="utf-8")) == p
    assert run_mass.make_plan(["codex", "gemma-4"], srcs, n_free=20, path=tmp_path / "plan.json") == p
    with pytest.raises(RuntimeError):
        run_mass.make_plan(["codex"], srcs, n_free=20, path=tmp_path / "plan.json")  # 途中で計画を変えない


def expected_lines(text):
    m = re.search(r"次の (\d+) 文", text) or re.search(r"(\d+) 文書いて", text)
    return int(m.group(1))


def fake_reply(text, tag):
    return "\n".join(f"{tag}の文{i}やねん" for i in range(expected_lines(text)))


PAIRS = [{"id": f"M003-{i:03d}", "standard": f"標{i}", "dialect": f"方{i}"} for i in range(20)]
RULES = [{"key": "k", "rule": "r", "sample": "a → b"}]


def small_plan(gens):
    srcs = [{"id": f"s{i}", "text": f"文{i}。"} for i in range(30)]
    return mass.plan(srcs, n_free=10, generators=gens, conv_size=10, free_size=5)


def test_run_codex_mass_saves_every_codex_batch(tmp_path):
    plan = small_plan(["codex", "gemma-4"])
    calls = []

    def complete(text):
        calls.append(text)
        return fake_reply(text, "c")

    n = run_mass.run_codex_mass(plan, complete=complete, work=tmp_path, rules=RULES, pairs=PAIRS, workers=2)
    mine = [b for b in plan if b["generator"] == "codex"]
    assert n == len(mine) == len(calls)
    for b in mine:
        saved = json.loads((tmp_path / "batches" / f"{b['id']}.json").read_text(encoding="utf-8"))
        assert saved["status"] == "ok" and saved["model"] == "codex exec" and len(saved["lines"]) == b["n"]
    assert run_mass.run_codex_mass(plan, complete=complete, work=tmp_path, rules=RULES, pairs=PAIRS) == 0  # 続きから


def test_run_open_mass_checks_relay_first_and_destroys(tmp_path):
    gens = ["gpt-oss-120b", "gemma-4", "qwen3-swallow-32b"]
    plan = small_plan(gens)
    events = []

    class Inst:
        id, dph, deadline_at = 5, 1.4, time.time() + 3600

    @contextmanager
    def session_fn(gpu, image, max_price, **kw):
        events.append(("open", kw["create_opts"]["env"]))
        yield Inst()
        events.append(("closed",))

    class FakeRemote:
        def __init__(self, ctl, vllm, token, deadline_at):
            assert ctl == vllm == "http://c"
            self.args = None

        def wait_up(self, **kw):
            return {}

        def wait_preflight(self, **kw):
            return {"preflight": "ok", "fixes": []}

        def serve(self, model, args):
            events.append(("serve", model))

        def wait_ready(self, model, **kw):
            if model.startswith("tokyotech"):
                raise ServeFailed("oom")
            return {"phase": "ready"}

    def relay(url, token):
        events.append(("relay", url))
        return {"no_token": 401, "unknown_path": 404, "models": 200}

    def chat_fn(url, model, text, deadline_at, api_key, timeout):
        assert url == "http://c" and api_key
        assert ("relay", "http://c") in events  # 量産の前に中継を確かめている
        return fake_reply(text, model[:3])

    res = run_mass.run_open_mass(plan, gens, max_price=1.5, est_hours=2, client=object(), session_fn=session_fn,
                                 remote_factory=FakeRemote, chat_fn=chat_fn, relay_fn=relay,
                                 wait_endpoint_fn=lambda c, i, ports, poll, max_wait: {8001: "http://c"},
                                 work=tmp_path, rules=RULES, pairs=PAIRS, poll=0, workers=3)
    assert events[0][1] == {"-p 8001:8001": "1"} and events[-1] == ("closed",)
    assert [e for e in events if e[0] == "relay"] == [("relay", "http://c")]
    assert res["done"]["gpt-oss-120b"] == len([b for b in plan if b["generator"] == "gpt-oss-120b"])
    assert "qwen3-swallow-32b" in res["failed"]
    assert mass.pending(plan, "qwen3-swallow-32b", tmp_path)  # 失敗した分は残る
    assert not mass.pending(plan, "gemma-4", tmp_path)


def test_run_open_mass_stops_when_relay_check_fails(tmp_path):
    plan = small_plan(["gemma-4"])

    @contextmanager
    def session_fn(*a, **kw):
        class I:
            id, dph, deadline_at = 5, 1.4, time.time() + 3600
        yield I()

    class R:
        def __init__(self, *a, **kw): pass
        def wait_up(self, **kw): return {}
        def wait_preflight(self, **kw): return {"preflight": "ok"}
        def serve(self, *a): pass
        def wait_ready(self, *a, **kw): return {"phase": "ready"}

    def relay(url, token):
        raise RuntimeError("relay check failed")

    with pytest.raises(RuntimeError, match="relay"):
        run_mass.run_open_mass(plan, ["gemma-4"], max_price=1.5, est_hours=2, client=object(), session_fn=session_fn,
                               remote_factory=R, chat_fn=lambda *a, **k: pytest.fail("must not generate"),
                               relay_fn=relay, wait_endpoint_fn=lambda c, i, ports, poll, max_wait: {8001: "http://c"},
                               work=tmp_path, rules=RULES, pairs=PAIRS, poll=0)


def test_build_writes_outputs_manifest_and_keeps_rejected_out_of_gen_dir(tmp_path):
    plan = small_plan(["codex", "gemma-4"])
    work = tmp_path / "work"
    run_mass.run_codex_mass(plan, complete=lambda t: fake_reply(t, "コ"), work=work, rules=RULES, pairs=PAIRS)
    gen = tmp_path / "gen"
    res = run_mass.build_outputs(work=work, gen_dir=gen, eval_set=set(), restricted_dir=work)
    assert (gen / "codex.jsonl").exists() and not (gen / "rejected.jsonl").exists()
    assert (work / "rejected.jsonl").exists()
    man = json.loads((gen / "mass_manifest.json").read_text(encoding="utf-8"))
    assert man["claude_records"] == 0 and man["files"]["codex.jsonl"]["source"] == "codex"
    assert "Claude" in man["statement"] and man["stats"] == res["stats"]
    # 文言は実際の生成元から作る（使っていないオープンモデルの名前を出さない）
    assert "Codex" in man["statement"] and "gemma" not in man["statement"].lower() and "Qwen" not in man["statement"]
    assert man["generators"]["codex"]["cli_version"] == run_mass.CODEX_INFO["cli_version"]
    assert man["generators"]["codex"]["model"] == run_mass.CODEX_INFO["model"]


def test_map_batches_cancels_queued_batches_when_one_aborts():
    """N1: 例外（BudgetExceeded や Ctrl-C）で止まったら、待ち行列のバッチを走らせずに抜ける。"""
    import threading

    from keihan_tools.gen import run_mass

    ran: list[int] = []
    lock = threading.Lock()

    def fn(i):
        if i == 0:
            raise RuntimeError("abort")
        with lock:
            ran.append(i)
        return i

    import pytest
    with pytest.raises(RuntimeError):
        run_mass.map_batches(fn, list(range(50)), workers=1)
    assert len(ran) < 49


def test_map_batches_returns_results_in_order():
    from keihan_tools.gen import run_mass

    assert run_mass.map_batches(lambda i: i * 2, [1, 2, 3], workers=2) == [2, 4, 6]
