# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""C2 修正ラウンド 1: 比較項目の偏り（同一文の統合・候補ごとの判定・表示位置の均等化・句点）、
規則表の機械的な検査、費用見積もり（ストレージ込み・段階の累計）、試作の行数不一致、見本の除外。"""
import json
from collections import Counter

import pytest

from keihan_tools import vast
from keihan_tools.gen import c2, run_c2

GENS = ("codex", "gpt-oss-120b", "qwen3-swallow-32b", "gemma-4")


def rec(task, idx, text, inp=None):
    return {"text": text, "meta": {"task": task, "index": idx, "input": inp}}


def distinct_pilot(n_convert):
    return {g: [rec("convert", i, f"{g}の文{i}や", f"src{i}") for i in range(n_convert)] for g in GENS}


RULES = [{"key": f"k{i}", "rule": f"r{i}", "sample": f"a{i} → b{i}"} for i in range(12)]


# ---- 1. 比較項目 ----

def test_identical_sentences_are_merged_and_key_lists_every_generator():
    pilot = distinct_pilot(1)
    pilot["codex"][0]["text"] = "同じ文や"
    pilot["gemma-4"][0]["text"] = "同じ文や。"  # 句点だけ違うものも表示上は同じなので 1 つにまとめる
    key = {}
    items = [i for i in c2.review_items(RULES, pilot, key_out=key) if i["kind"] == "model_compare"]
    it = items[0]
    assert len(it["candidates"]) == 3
    k = key[it["id"]]
    assert all(isinstance(v, list) for v in k.values())
    merged = [lab for lab, gens in k.items() if len(gens) == 2]
    assert len(merged) == 1 and sorted(k[merged[0]]) == ["codex", "gemma-4"]
    assert sorted(g for gens in k.values() for g in gens) == sorted(GENS)


def test_compare_items_are_judged_per_candidate():
    items = c2.review_items(RULES, distinct_pilot(2), key_out={})
    for it in items:
        if it["kind"] == "model_compare":
            assert it["meta"]["judge"] == "each" and it["meta"]["mode"] == "text"
        else:
            assert it["meta"].get("judge") != "each"


def positions(items, key):
    pos = Counter()
    for it in items:
        if it["kind"] != "model_compare":
            continue
        for j, c in enumerate(it["candidates"]):
            for g in key[it["id"]][c["label"]]:
                pos[(g, j)] += 1
    return pos


def test_positions_are_balanced_like_a_latin_square():
    key = {}
    items = c2.review_items(RULES, distinct_pilot(8), key_out=key)
    pos = positions(items, key)
    assert {pos[(g, j)] for g in GENS for j in range(4)} == {2}  # 8 問なら各生成元が各位置にちょうど 2 回
    key = {}
    pos = positions(c2.review_items(RULES, distinct_pilot(10), key_out=key), key)
    for g in GENS:
        counts = [pos[(g, j)] for j in range(4)]
        assert max(counts) - min(counts) <= 1  # 10 問でも差は 1 以内


def test_positions_form_a_williams_square_so_predecessors_are_balanced_too():
    order = c2.position_order(GENS)
    assert len(order) == 4 and all(sorted(r) == sorted(GENS) for r in order)
    assert all(sorted(r[j] for r in order) == sorted(GENS) for j in range(4))  # 各位置に各生成元が 1 回
    pairs = Counter((r[j - 1], r[j]) for r in order for j in range(1, 4))
    assert len(pairs) == 12 and set(pairs.values()) == {1}  # 直前の生成元の組（順序付き 12 組）が 1 回ずつ
    key = {}
    items = [i for i in c2.review_items(RULES, distinct_pilot(8), key_out=key) if i["kind"] == "model_compare"]
    prev = Counter()
    for it in items:
        gens = [key[it["id"]][c["label"]][0] for c in it["candidates"]]
        prev.update(zip(gens, gens[1:]))
    assert set(prev.values()) == {2} and len(prev) == 12


def test_merged_candidate_sits_at_a_seeded_choice_among_its_generators_positions():
    pilot = distinct_pilot(8)
    for i in range(8):
        pilot["qwen3-swallow-32b"][i]["text"] = pilot["codex"][i]["text"]
    key = {}
    items = [i for i in c2.review_items(RULES, pilot, key_out=key) if i["kind"] == "model_compare"]
    order = c2.position_order(GENS)
    took_later = 0
    for n, it in enumerate(items):
        row = order[n % len(order)]
        merged = next(c for c in it["candidates"] if len(key[it["id"]][c["label"]]) == 2)
        slot = c2.merged_slot(["codex", "qwen3-swallow-32b"], row, it["id"])
        assert slot in (row.index("codex"), row.index("qwen3-swallow-32b"))
        slots = {c["label"]: (slot if c is merged else row.index(key[it["id"]][c["label"]][0])) for c in it["candidates"]}
        assert [c["label"] for c in it["candidates"]] == sorted(slots, key=slots.get)  # 割り当てた位置の順に並ぶ
        took_later += slot != min(row.index("codex"), row.index("qwen3-swallow-32b"))
    assert 0 < took_later < len(items)  # いつも前に来るわけではない
    key2 = {}
    c2.review_items(RULES, pilot, key_out=key2)
    assert key2 == key  # 固定シードなので同じ


def test_display_text_normalizes_final_punctuation():
    assert c2.display_text("行くで") == "行くで。"
    assert c2.display_text("行くで。") == "行くで。"
    assert c2.display_text("行くで．  ") == "行くで。"
    assert c2.display_text("行くん?") == "行くん？"
    assert c2.display_text("ほんまや!") == "ほんまや！"
    assert c2.display_text("せやな…。") == "せやな…。"


def test_candidates_are_displayed_with_normalized_endings_but_pilot_is_untouched():
    pilot = distinct_pilot(2)
    pilot["gpt-oss-120b"][0]["text"] = "句点なしや"
    before = json.dumps(pilot, ensure_ascii=False)
    items = c2.review_items(RULES, pilot, key_out={})
    for it in items:
        if it["kind"] == "model_compare":
            assert all(c["text"][-1] in "。？！" for c in it["candidates"])
    assert json.dumps(pilot, ensure_ascii=False) == before


def test_aggregate_naturalness_counts_merged_candidates_for_each_generator():
    key = {"model_compare-0001": {"A": ["codex", "gemma-4"], "B": ["qwen3-swallow-32b"], "C": ["gpt-oss-120b"]},
           "model_compare-0002": {"A": ["gpt-oss-120b"], "B": ["codex"], "C": ["gemma-4"], "D": ["qwen3-swallow-32b"]}}
    results = [
        {"id": "model_compare-0001", "verdict": "judged", "cands": {"A": "natural", "B": "unnatural", "C": "natural"}},
        {"id": "model_compare-0002", "verdict": "judged", "cands": {"A": "unnatural", "B": "natural", "C": "unnatural"}},
        {"id": "rule-0001", "verdict": "ok"},
    ]
    agg = c2.aggregate(results, key)
    assert agg["codex"] == {"natural": 2, "judged": 2, "rate": 1.0}
    assert agg["gemma-4"] == {"natural": 1, "judged": 2, "rate": 0.5}
    assert agg["qwen3-swallow-32b"] == {"natural": 0, "judged": 1, "rate": 0.0}  # 未判定の D は数えない
    assert agg["gpt-oss-120b"]["judged"] == 2


# ---- 3. 規則表の機械的な検査 ----

def test_check_rules_drops_broken_rules_mechanically():
    rules = [
        {"key": "否定", "rule": "「ない」→「へん」", "sample": "行かない → 行かへん"},  # 残る
        {"key": "断定", "rule": "そのまま", "sample": "雨だ → 雨だ"},  # 例が自己置換
        {"key": "語尾", "rule": "「です」→「です」にする", "sample": "そうです → そうですわ"},  # 規則が自己置換
        {"key": "丁寧", "rule": "「ます」→「まんねん」", "sample": "行きます → 行きまんねん"},  # 禁止語
        {"key": "丁寧2", "rule": "でっせを付ける", "sample": "a → b"},
        {"key": "京都", "rule": "x", "sample": "そうだ → そうどす"},
        {"key": "神戸", "rule": "x", "sample": "知っている → 知っとう"},
        {"key": "", "rule": "r", "sample": "a → b"},  # 空欄
        {"key": "k", "rule": "  ", "sample": "a → b"},
        {"key": "k", "rule": "r", "sample": ""},
        {"key": "感謝", "rule": "おおきに", "sample": "ありがとう → おおきに"},  # 「とう」を含むが神戸の形ではない
    ]
    kept, dropped = c2.check_rules(rules)
    assert kept == [0, 10]
    reasons = {d["index"]: d["reason"] for d in dropped}
    assert set(reasons) == {1, 2, 3, 4, 5, 6, 7, 8, 9}
    assert "self" in reasons[1] and "self" in reasons[2]
    assert "まんねん" in reasons[3] and "でっせ" in reasons[4] and "どす" in reasons[5] and "とう" in reasons[6]
    assert "empty" in reasons[7] and "empty" in reasons[8] and "empty" in reasons[9]


def test_self_replacement_with_arrow_inside_brackets_is_dropped():
    rules = [
        {"key": "丁寧否定", "rule": "「ません→へん／ひん＋のです」に対応する形、縮約形「へんのです→へんのです」は作らない", "sample": "a → b"},
        {"key": "形容詞", "rule": "「いい／よい→ええ」。否定・過去は「よくない→ようない」「よかった→よかった」。", "sample": "いい → ええ"},
        {"key": "否定", "rule": "「ない→へん」「いい／よい→ええ」", "sample": "行かない → 行かへん"},  # 残る
        {"key": "連鎖", "rule": "「する → し → し」", "sample": "a → b"},  # 括弧の中に連なっても 1 組でも同じなら落とす
    ]
    kept, dropped = c2.check_rules(rules)
    assert kept == [2]
    assert [d["index"] for d in dropped] == [0, 1, 3] and all("self" in d["reason"] for d in dropped)


def test_make_rules_records_check_and_load_table_uses_kept_rules(tmp_path):
    raw = json.dumps([{"key": "a", "rule": "r", "sample": "x → y"}, {"key": "b", "rule": "r", "sample": "x → x"}])
    doc = run_c2.make_rules("codex", lambda t: raw, out_dir=tmp_path, raw_dir=tmp_path / "raw")
    assert len(doc["rules"]) == 2  # 元の出力はそのまま残す
    assert doc["check"]["kept"] == [0] and doc["check"]["dropped"][0]["index"] == 1
    assert [r["key"] for r in run_c2.load_table(tmp_path)] == ["a"]
    assert run_c2.load_table_indexed(tmp_path) == [(0, doc["rules"][0])]


def test_rule_items_use_only_kept_rules_with_original_index():
    rules = list(RULES)
    rules[3] = {"key": "k3", "rule": "r", "sample": "同じ → 同じ"}
    items = c2.review_items(rules, {}, key_out={})
    idx = [i["meta"]["rule_index"] for i in items if i["kind"] == "rule"]
    assert 3 not in idx and len(idx) == 10


# ---- 5. 見本・試作の行数 ----

def test_examples_exclude_pairs_whose_standard_equals_dialect():
    pairs = [{"id": str(i), "standard": f"s{i}", "dialect": f"s{i}" if i % 2 else f"d{i}"} for i in range(40)]
    ex = c2.pick_examples(pairs, "call", k=8)
    assert len(ex) == 8 and all(e["standard"] != e["dialect"] for e in ex)


def test_pilot_batch_with_wrong_line_count_is_discarded(tmp_path):
    prompts = {"convert": {"id": "c", "n": 7, "sources": [{"id": f"s{i}", "text": f"t{i}"} for i in range(7)], "text": "CONV"},
               "free": {"id": "f", "n": 3, "sources": None, "text": "FREE"}}

    def complete(text):
        return "\n".join(f"文{i}" for i in range(6 if text == "CONV" else 3))  # 変換は 6 行（1 行足りない）

    recs = run_c2.run_pilot("codex", complete, prompts, out_dir=tmp_path, raw_dir=tmp_path / "raw")
    assert [r.meta["task"] for r in recs] == ["free"] * 3
    assert (tmp_path / "raw" / "pilot-codex-convert.txt").exists()  # 捨てた分も生の出力は残る
    log = json.loads((tmp_path / "pilot" / "codex.discarded.json").read_text())
    assert log == [{"task": "convert", "expected": 7, "returned": 6}]


# ---- 4. 費用 ----

def test_effective_dph_includes_storage_like_the_real_bill():
    # 実際の請求: offer の dph_total 1.064/h に対し、260GB で約 1.39〜1.42/h
    offer = {"dph_total": 1.064, "storage_cost": 0.93}
    assert 1.39 <= vast.effective_dph(offer, 260) <= 1.42
    assert vast.effective_dph({"dph_total": 1.0}, 260) == 1.0  # storage_cost が無ければそのまま


def test_find_offer_ranks_by_effective_price_and_respects_cap(monkeypatch):
    cl = vast.VastClient(api_key="k")
    offers = [{"id": 1, "dph_total": 1.00, "storage_cost": 1.5}, {"id": 2, "dph_total": 1.10, "storage_cost": 0.1}]
    monkeypatch.setattr(cl, "_req", lambda m, p, **kw: {"offers": [dict(o) for o in offers]})
    o = cl.find_offer("A100", 1.3, disk_gb=260)
    assert o["id"] == 2 and o["effective_dph"] == pytest.approx(1.1 + 0.1 * 260 / 720)
    with pytest.raises(RuntimeError):
        cl.find_offer("A100", 1.1, disk_gb=260)  # 実効単価で上限を超える


def test_session_uses_effective_dph_for_instance(tmp_path):
    class C:
        def __init__(self):
            self.instances, self.kw = [], {}

        def find_offer(self, gpu, max_price, **kw):
            self.kw = kw
            return {"id": 7, "dph_total": 1.064, "effective_dph": 1.40}

        def create_instance(self, offer_id, image, label=None, **kw):
            self.instances.append({"id": 99, "label": label})
            return 99

        def list_instances(self):
            return list(self.instances)

        def destroy_instance(self, iid):
            self.instances = []

        def billed_cost(self, iid):
            return 0.1

    c = C()
    with vast.session("A100", "img", 1.5, client=c, ledger=tmp_path / "l.jsonl", est_hours=1,
                      create_opts={"disk": 260}) as inst:
        assert inst.dph == 1.40
    assert c.kw.get("disk_gb") == 260


def test_cost_since_sums_ledger_lines_after_phase_start(tmp_path):
    led = tmp_path / "l.jsonl"
    led.write_text("\n".join(json.dumps(x) for x in [
        {"instance_id": 1, "cost": 5.0, "ts": 100.0}, {"instance_id": 2, "cost": 0.5, "ts": 200.0},
        {"instance_id": 3, "cost": 0.2958, "ts": 300.0}]) + "\n")
    assert vast.cost_since(150.0, led) == pytest.approx(0.7958)


def test_phase_cap_adds_spent_in_phase_to_estimate(tmp_path):
    led = tmp_path / "l.jsonl"
    led.write_text(json.dumps({"instance_id": 1, "cost": 0.7958, "ts": 1000.0}) + "\n")
    run_c2.phase_check(1.42, 2.5, cap=6.0, phase_start=900.0, ledger=led)  # 0.80 + 3.55 = 4.35 <= 6
    with pytest.raises(SystemExit):
        run_c2.phase_check(1.42, 4.0, cap=6.0, phase_start=900.0, ledger=led)  # 0.80 + 5.68 > 6
    with pytest.raises(SystemExit):
        run_c2.phase_check(2.0, 2.5, cap=5.5, phase_start=900.0, ledger=led)  # 0.80 + 5.0 > 5.5


def test_tally_reads_results_and_key(tmp_path, capsys):
    key = {"model_compare-0001": {"A": ["codex", "gemma-4"], "B": ["gpt-oss-120b"]}}
    (tmp_path / "k.json").write_text(json.dumps(key))
    (tmp_path / "r.json").write_text(json.dumps([{"id": "model_compare-0001", "cands": {"A": "natural", "B": "unnatural"}}]))
    agg = run_c2.tally(tmp_path / "r.json", tmp_path / "k.json")
    assert agg["codex"]["rate"] == 1.0 and agg["gpt-oss-120b"]["rate"] == 0.0
    run_c2.main(["tally", "--results", str(tmp_path / "r.json"), "--key", str(tmp_path / "k.json")])
    assert "gemma-4" in capsys.readouterr().out


def test_pilot_prompt_ids_were_bumped_after_round1():
    assert run_c2.PILOT_IDS == {"convert": "c2-pilot-convert-v2", "free": "c2-pilot-free-v2"}
