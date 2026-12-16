# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""run_c2 の流れを偽の Codex / vast / vLLM で通す（実費・実呼び出しなし）。"""
import contextlib
import json
import time

import pytest

from keihan_tools import vast
from keihan_tools.gen import run_c2
from keihan_tools.gen.remote import ServeFailed


@pytest.fixture
def cpjd(tmp_path):
    d = tmp_path / "cpjd"
    (d / "M003").mkdir(parents=True)
    std = "".join(f"{n:03d}: 標準の文その{n}です。\n" for n in range(1, 21))
    dia = "".join(f"{n:03d}: 方言の文その{n}や。\n" for n in range(1, 21))
    (d / "common_set2.txt").write_text(std, encoding="utf-8")
    (d / "M003" / "transcript.txt").write_text(dia, encoding="utf-8")
    (d / "common_set1.txt").write_text("".join(f"{n:03d}: 変換元の文その{n}だ。\n" for n in range(1, 21)), encoding="utf-8")
    (d / "speaker-info.csv").write_text(
        ",speaker,gender,place,dialect,parallel-common\n14,M003,m,oosaka,oosaka-ben,common_set2.txt\n", encoding="utf-8")
    return d


RULES_JSON = json.dumps([{"key": f"k{i}", "rule": f"r{i}", "sample": f"s{i}"} for i in range(15)], ensure_ascii=False)


def fake_model(tag):
    def complete(text, *a, **kw):
        if "JSON" in text and "項目キーワード" in text:
            return "```json\n" + RULES_JSON + "\n```"
        n = 7 if "変換してください" in text else 3
        return "\n".join(f"{i + 1}. {tag}{i}" for i in range(n))
    return complete


def test_codex_rules_then_pilot_then_review(tmp_path, cpjd):
    out, raw = tmp_path / "gen", tmp_path / "raw"
    doc = run_c2.make_rules("codex", fake_model("C"), out_dir=out, raw_dir=raw)
    assert doc["source"] == "codex" and len(doc["rules"]) == 15 and doc["calls"] == 1
    prompts = run_c2.pilot_prompts(run_c2.load_table(out), cpjd)
    run_c2.save_prompts(prompts, out)
    recs = run_c2.run_pilot("codex", fake_model("C"), prompts, out_dir=out, raw_dir=raw)
    assert [r.text for r in recs] == [f"C{i}" for i in range(7)] + [f"C{i}" for i in range(3)]
    assert recs[0].meta["input"] == prompts["convert"]["sources"][0]["text"]
    rows = [json.loads(x) for x in (out / "pilot" / "codex.jsonl").read_text(encoding="utf-8").splitlines()]
    assert {r["source"] for r in rows} == {"codex"} and len(rows) == 10
    for g in run_c2.OPEN_ORDER:
        run_c2.run_pilot(g, fake_model(g[:1].upper()), prompts, out_dir=out, raw_dir=raw)
    review_dir = tmp_path / "review"
    review_dir.mkdir()
    items = run_c2.build_review(out_dir=out, review_dir=review_dir, key_path=tmp_path / "work" / "key.json")
    assert len(items) == 20  # 規則 10 + モデル比較 10（変換 7 + 自由 3）
    assert (review_dir / run_c2.REVIEW_NAME).read_text(encoding="utf-8") == (out / "review" / run_c2.REVIEW_NAME).read_text(encoding="utf-8")
    key = json.loads((tmp_path / "work" / "key.json").read_text())
    assert sorted(g for gens in key["model_compare-0001"].values() for g in gens) == sorted(run_c2.ALL_GENERATORS)


def test_rules_retry_then_keep_raw_on_failure(tmp_path):
    calls = []

    def bad(text):
        calls.append(1)
        return "ごめんなさい"

    doc = run_c2.make_rules("gpt-oss-120b", bad, out_dir=tmp_path, raw_dir=tmp_path / "raw", tries=2)
    assert len(calls) == 2 and doc["rules"] == [] and doc["raw"] == "ごめんなさい" and doc["parse_error"]
    assert doc["source"] == "open-llm"


def test_prompts_must_not_change_between_generators(tmp_path, cpjd):
    out = tmp_path / "gen"
    run_c2.make_rules("codex", fake_model("C"), out_dir=out, raw_dir=tmp_path / "raw")
    p = run_c2.pilot_prompts(run_c2.load_table(out), cpjd)
    run_c2.save_prompts(p, out)
    p["free"]["text"] += "x"
    with pytest.raises(RuntimeError):
        run_c2.save_prompts(p, out)


def test_serve_args_fall_back():
    a = run_c2.serve_args("gemma-4")
    assert "--reasoning-parser" in a[0] and "gemma4" in a[0] and "--limit-mm-per-prompt" in a[0]
    assert "--enforce-eager" in a[1] and "--reasoning-parser" not in a[2]


def test_run_open_flow_with_fakes(tmp_path, cpjd, monkeypatch):
    out, raw = tmp_path / "gen", tmp_path / "raw"
    run_c2.make_rules("codex", fake_model("C"), out_dir=out, raw_dir=raw)
    monkeypatch.setattr(vast, "cost_so_far", lambda *a, **k: 0.0)
    events = []

    @contextlib.contextmanager
    def session_fn(gpu, image, max_price, **kw):
        events.append(("session", gpu, image, max_price, kw["est_hours"], sorted(kw["create_opts"])))
        assert kw["offer_filters"]["machine_id"] == {"notin": [148180]}
        yield vast.Instance(id=5, dph=1.0, deadline_at=time.time() + 3600)
        events.append(("closed",))

    class FakeRemote:
        def __init__(self, ctl, vurl, token, deadline_at):
            self.model = None

        def wait_up(self, poll, max_wait):
            return {"diag": {}}

        def wait_preflight(self, poll, max_wait):
            return {"preflight": "ok", "fixes": []}

        def serve(self, model, args):
            events.append(("serve", model, tuple(args)))
            self.model, self.args = model, args

        def wait_ready(self, model, poll, on_status=None, max_wait=None):
            if model.startswith("tokyotech") and "--enforce-eager" not in self.args:
                raise ServeFailed("oom")  # Qwen は 1 回目失敗 → 次の設定
            if model.startswith("google"):
                raise ServeFailed("always")  # Gemma は全滅 → 記録して続行
            return {"phase": "ready"}

    def chat_fn(url, model, text, deadline_at, api_key, timeout):
        assert deadline_at is not None and api_key and url == "http://c"  # vLLM へは制御サーバの中継経由
        return fake_model(model[:1])(text)

    res = run_c2.run_open(max_price=1.2, est_hours=2.5, client=object(), session_fn=session_fn,
                          remote_factory=FakeRemote, chat_fn=chat_fn,
                          wait_endpoint_fn=lambda c, i, ports, poll, max_wait: {p: "http://c" for p in ports if p == 8001},
                          out_dir=out, raw_dir=raw, cpjd=cpjd, poll=0, exclude_machines=[148180])
    assert events[0][3] == 1.2 and events[-1] == ("closed",)
    assert set(res["served"]) == {"gpt-oss-120b", "qwen3-swallow-32b"} and "gemma-4" in res["failed"]
    assert len([e for e in events if e[0] == "serve" and e[1].startswith("google")]) == 3
    assert json.loads((out / "rules" / "gpt-oss-120b.json").read_text())["source"] == "open-llm"
    for g in ("gpt-oss-120b", "qwen3-swallow-32b"):
        rows = [json.loads(x) for x in (out / "pilot" / f"{g}.jsonl").read_text(encoding="utf-8").splitlines()]
        assert len(rows) == 10 and {r["source"] for r in rows} == {"open-llm"} and {r["generator"] for r in rows} == {g}


def test_main_refuses_estimate_over_phase_cap():
    with pytest.raises(SystemExit):
        run_c2.main(["open", "--max-price", "3", "--est-hours", "2.5"])
