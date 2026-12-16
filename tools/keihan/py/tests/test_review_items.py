# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
import json
import pytest
from keihan_tools.review_items import BUDGETS, make_items, write_jsonl, write_key


def _entries(n, kind="word"):
    return [{"text": f"語{i}", "moras": ["ご", "い"], "candidates": [{"generator": "gen_a", "pitch": "LH"}]} for i in range(n)]


def test_budget_total_is_300():
    assert sum(BUDGETS.values()) == 300
    assert BUDGETS == {"model_compare": 30, "rule": 10, "word": 100, "train_spot": 30, "eval_sentence": 100, "wikt_spot": 30}


@pytest.mark.parametrize("kind", list(BUDGETS))
def test_cap_per_kind(kind):
    items = make_items(kind, _entries(BUDGETS[kind] + 50), key_out={})
    assert len(items) == BUDGETS[kind]
    assert all(i["kind"] == kind for i in items)
    assert len({i["id"] for i in items}) == len(items)


def test_unknown_kind_rejected():
    with pytest.raises(ValueError):
        make_items("bogus", [])


def test_model_compare_hides_generator_and_shuffles():
    entries = [
        {"text": f"文{i}", "moras": ["あ", "い", "う"], "candidates": [
            {"generator": "SECRET_ruleA", "pitch": "LHH"},
            {"generator": "SECRET_modelB", "pitch": "LHL"},
            {"generator": "SECRET_modelC", "pitch": "HLL"},
        ], "meta": {"generator": "SECRET_ruleA", "src": "x"}}
        for i in range(30)
    ]
    key = {}
    items = make_items("model_compare", entries, seed=1, key_out=key)
    blob = json.dumps(items, ensure_ascii=False)
    assert "SECRET" not in blob and "generator" not in blob
    first_gens = {key[i["id"]][i["candidates"][0]["label"]] for i in items}
    assert len(first_gens) > 1  # order is shuffled
    assert all(set(c) == {"label", "pitch"} for i in items for c in i["candidates"])
    assert key[items[0]["id"]]  # answer key kept separately


def test_deterministic_with_seed_and_ids_stable():
    a = make_items("model_compare", _entries(5), seed=3, key_out={})
    b = make_items("model_compare", _entries(5), seed=3, key_out={})
    assert a == b


def test_write_jsonl(tmp_path):
    p = tmp_path / "x.jsonl"
    write_jsonl(p, make_items("rule", _entries(3)))
    lines = p.read_text(encoding="utf-8").splitlines()
    assert len(lines) == 3 and json.loads(lines[0])["kind"] == "rule"


def _cmp(n=3):
    return [{"text": f"文{i}", "moras": ["あ", "い"], "candidates": [
        {"generator": "G1", "pitch": "LH"}, {"generator": "G2", "pitch": "HL"}]} for i in range(n)]


def test_model_compare_requires_key_out():
    with pytest.raises(ValueError):
        make_items("model_compare", _cmp())


def test_write_key_roundtrip_and_not_in_review_dir(tmp_path):
    key = {}
    make_items("model_compare", _cmp(), seed=5, key_out=key)
    review = tmp_path / "review"
    review.mkdir()
    with pytest.raises(ValueError):
        write_key(review / "key.json", key, review_dir=review)
    out = tmp_path / "private" / "key.json"
    write_key(out, key, review_dir=review)
    assert json.loads(out.read_text(encoding="utf-8")) == key


def test_moras_required():
    e = _entries(1)
    del e[0]["moras"]
    with pytest.raises(ValueError):
        make_items("word", e)


def test_moras_pitch_length_mismatch_raises():
    e = _entries(1)
    e[0]["candidates"][0]["pitch"] = "LHH"
    with pytest.raises(ValueError):
        make_items("word", e)
