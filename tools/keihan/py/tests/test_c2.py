# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""C2: 規則表と試作のプロンプト・解析・内容を見ない抽出・確認項目。"""
import json

import pytest

from keihan_tools.gen import c2
from keihan_tools.gen.vllm_runner import MODELS, chat


@pytest.fixture
def cpjd(tmp_path):
    d = tmp_path / "cpjd"
    (d / "M003").mkdir(parents=True)
    (d / "common_set2.txt").write_text("001: 標準一。\n002: 標準二。\n003: 標準三。\n", encoding="utf-8")
    (d / "M003" / "transcript.txt").write_text("001: 方言一や。\n002: 方言二やん。\n003: 方言三。\n", encoding="utf-8")
    (d / "common_set1.txt").write_text(
        "001: みじかい\n002: ちょうどよい長さの文です。\n003: これはとてもとてもとても長すぎる文でありまして困ります。\n"
        "004: もう一つの普通の文だ。\n", encoding="utf-8")
    (d / "speaker-info.csv").write_text(
        ",speaker,gender,place,dialect,parallel-common\n14,M003,m,oosaka,oosaka-ben,common_set2.txt\n", encoding="utf-8")
    return d


def test_load_osaka_pairs_joins_by_number(cpjd):
    pairs = c2.load_osaka_pairs(cpjd)
    assert pairs[0] == {"id": "M003-001", "standard": "標準一。", "dialect": "方言一や。"}
    assert len(pairs) == 3


def test_osaka_speaker_is_read_from_speaker_info(cpjd):
    assert c2.osaka_speaker(cpjd) == ("M003", "common_set2.txt")


def test_examples_rotate_per_call_but_match_across_generators(cpjd):
    pairs = [{"id": str(i), "standard": f"s{i}", "dialect": f"d{i}"} for i in range(50)]
    a = c2.pick_examples(pairs, "conv", k=8)
    assert a == c2.pick_examples(pairs, "conv", k=8)  # 同じ呼び出しは全生成元で同じ見本
    assert a != c2.pick_examples(pairs, "free", k=8)  # 呼び出しごとに入れ替える
    assert len(a) == 8


def test_pick_sources_is_seeded_and_length_bounded(cpjd):
    src = c2.pick_sources(cpjd, k=2, min_chars=8, max_chars=14)
    assert [s["id"] for s in src] == sorted(s["id"] for s in src)
    assert all(8 <= len(s["text"]) <= 14 for s in src)
    assert src == c2.pick_sources(cpjd, k=2, min_chars=8, max_chars=14)


def test_rules_prompt_follows_c1_10_appendix_and_brief():
    p = c2.rules_prompt()
    for must in ("JSON", "key", "rule", "sample", "否定", "へん", "ひん", "大阪市", "仮名", "断定", "音韻変化",
                 "固有名詞，数字，専門用語は絶対に変更しないこと"):
        assert must in p, must


def test_parse_rules_accepts_fenced_json_and_rejects_garbage():
    raw = 'はい\n```json\n[{"key": "否定", "rule": "r", "sample": "a → b"}]\n```\n'
    assert c2.parse_rules(raw) == [{"key": "否定", "rule": "r", "sample": "a → b"}]
    with pytest.raises(ValueError):
        c2.parse_rules("no json here")
    with pytest.raises(ValueError):
        c2.parse_rules('[{"key": "x"}]')  # rule が無い


def test_sample_rule_indices_is_deterministic_and_content_blind():
    a = c2.sample_rule_indices(40, k=10)
    assert a == c2.sample_rule_indices(40, k=10) and len(set(a)) == 10 and a == sorted(a)
    assert c2.sample_rule_indices(5, k=10) == [0, 1, 2, 3, 4]


def test_pilot_prompt_contains_required_parts():
    rules = [{"key": "否定", "rule": "R1", "sample": "S1"}]
    ex = [{"id": "x", "standard": "STD", "dialect": "DIA"}]
    conv = c2.pilot_prompt("convert", rules, ex, sources=["元の文一", "元の文二"])
    free = c2.pilot_prompt("free", rules, ex, n=3)
    for p in (conv, free):
        for must in ("大阪市", "8〜25 モーラ", "やで", "まんねん", "でっせ", "どす", "とう", "R1", "S1", "STD", "DIA"):
            assert must in p, must
    assert "元の文一\n元の文二" in conv and "2 文" in conv
    assert "3 文" in free and "元の文一" not in free
    assert c2.pilot_prompt("convert", rules, ex, sources=["a"]).startswith(c2.pilot_prompt("free", rules, ex, n=1).split("\n\n")[0])


def test_clean_lines_strips_reasoning_and_numbering():
    raw = "<think>考え中</think>\n<|channel>thought\n<channel|>1. 一つ目や\n\n2）二つ目やん\n- 三つ目\n```\n"
    assert c2.clean_lines(raw) == ["一つ目や", "二つ目やん", "三つ目"]


def test_review_items_anonymize_generators_and_write_key(tmp_path):
    rules = [{"key": f"k{i}", "rule": f"r{i}", "sample": f"s{i}"} for i in range(12)]
    gens = ("codex", "gpt-oss-120b", "qwen3-swallow-32b", "gemma-4")
    pilot = {
        g: [{"text": f"T{n}-c{i}", "meta": {"task": "convert", "index": i, "input": f"src{i}"}} for i in range(2)]
        + [{"text": f"T{n}-f0", "meta": {"task": "free", "index": 0, "input": None}}]
        for n, g in enumerate(gens)
    }
    key = {}
    items = c2.review_items(rules, pilot, key_out=key, seed=1)
    kinds = [i["kind"] for i in items]
    assert kinds.count("rule") == 10 and kinds.count("model_compare") == 3
    blob = json.dumps(items, ensure_ascii=False)
    for g in ("codex", "gpt-oss", "qwen", "gemma"):
        assert g not in blob  # 生成元名は項目に出さない
    mc = [i for i in items if i["kind"] == "model_compare"]
    assert "src0" in mc[0]["text"]
    for it in mc:
        assert len(it["candidates"]) == 4 and it["meta"]["mode"] == "text"
        for c in it["candidates"]:
            assert c["text"].startswith(f"T{gens.index(key[it['id']][c['label']][0])}-")
    assert any(it["candidates"][0]["text"][:2] != "T0" for it in mc)  # 順番はシャッフルされる
    rule_items = [i for i in items if i["kind"] == "rule"]
    assert rule_items[0]["meta"]["rule_index"] in c2.sample_rule_indices(12, k=10)


def test_models_are_the_checked_hf_repos():
    assert MODELS == {
        "gpt-oss-120b": "openai/gpt-oss-120b",
        "qwen3-swallow-32b": "tokyotech-llm/Qwen3-Swallow-32B-RL-v0.2",
        "gemma-4": "google/gemma-4-31B-it",
    }


def test_chat_sends_api_key():
    seen = {}

    class R:
        def raise_for_status(self): pass
        def json(self): return {"choices": [{"message": {"content": "x"}}]}

    def post(url, json, timeout, headers=None):
        seen["headers"] = headers
        return R()

    assert chat("http://h", "m", "t", post=post, api_key="tok") == "x"
    assert seen["headers"] == {"Authorization": "Bearer tok"}


def test_write_key_refuses_review_dir(tmp_path):
    rd = tmp_path / "review"
    rd.mkdir()
    with pytest.raises(ValueError):
        c2.write_key(rd / "key.json", {"a": 1}, review_dir=rd)
    c2.write_key(tmp_path / "work" / "key.json", {"a": 1}, review_dir=rd)
    assert json.loads((tmp_path / "work" / "key.json").read_text()) == {"a": 1}
