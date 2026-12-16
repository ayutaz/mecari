# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""C2 Step 3: 生成元の機械的な関門、量産の割り振り、失敗型の規則検査、重複・評価文の除外。"""
import json
from collections import Counter

import pytest

from keihan_tools.gen import mass

GENS = ["codex", "gpt-oss-120b", "qwen3-swallow-32b", "gemma-4"]


def rec(task, text, inp=None, lines_returned=None, idx=0):
    m = {"task": task, "index": idx, "input": inp}
    if lines_returned is not None:
        m["lines_returned"] = lines_returned
    return {"text": text, "meta": m}


# ---- 大阪弁の文法標識（指示文の一覧: 文末の や／ねん／やん、否定の へん／ひん、はる） ----

@pytest.mark.parametrize("text", ["今日は休みや。", "そうやな。", "ええやろ？", "行くねん。", "ええやん", "知らへん。",
                                  "見いひん", "先生が来はる。", "言うてはった。", "雨やけど行くわ。"])
def test_marker_found(text):
    assert mass.has_marker(text)


@pytest.mark.parametrize("text", ["今日は休みです。", "部屋を片付ける。", "おもちゃを買った。", "春が来た。", "東京へ行く。"])
def test_marker_not_found(text):
    assert not mass.has_marker(text)


def test_norm_ignores_punctuation_and_spaces_only():
    assert mass.norm(" 雨が、降る。 ") == mass.norm("雨が降る") == "雨が降る"
    assert mass.norm("「本」（上）！？") == "本上"
    assert mass.norm("ラーメン") == "ラーメン"


# ---- 関門 ----

def test_gate_stats_and_decision():
    pilot = {
        "a": [rec("convert", "雨降ってるやん。", "雨が降っている。"), rec("convert", "行かへん", "行かない。"),
              rec("free", "ほんまやねん。")],
        "b": [rec("convert", "雨が降っている", "雨が降っている。"), rec("convert", "行かない。", "行かない。"),
              rec("free", "ほんまや。")],  # 入力そのまま 2/2
        "c": [rec("convert", "雨が降ってる。", "雨が降っている。"), rec("convert", "行かない？", "行くか？"),
              rec("free", "ほんまです。")],  # 標識 0/3
    }
    g = mass.gate(pilot, {})
    assert g["a"]["copy_rate"] == 0.0 and g["a"]["marker_rate"] == 1.0 and g["a"]["status"] == "pass"
    assert g["b"]["copy_rate"] == 1.0 and g["b"]["status"] == "fail"
    assert g["c"]["marker_rate"] == 0.0 and g["c"]["status"] == "fail"
    assert mass.GATE == {"max_copy_rate": 0.30, "min_marker_rate": 0.70, "max_mismatches": 0}


def test_gate_boundaries_are_inclusive():
    convert = [rec("convert", "X", "X")] * 3 + [rec("convert", "Yや", "Y")] * 7  # 写し 30%、標識 70%
    g = mass.gate({"a": convert}, {})
    assert g["a"]["copy_rate"] == pytest.approx(0.3) and g["a"]["marker_rate"] == pytest.approx(0.7)
    assert g["a"]["status"] == "pass"


def test_gate_counts_mismatches_and_asks_for_one_regeneration():
    ok = [rec("convert", "行かへん", "行かない", lines_returned=1)]
    over = [rec("convert", "行かへん", "行かない", lines_returned=2)]  # v1: 余分な行を切っていた
    g = mass.gate({"a": ok, "b": over, "c": ok}, {"c": [{"task": "free", "expected": 3, "returned": 2}]})
    assert g["a"]["mismatches"] == 0 and g["a"]["status"] == "pass"
    assert g["b"]["mismatches"] == 1 and g["b"]["status"] == "regenerate"
    assert g["c"]["mismatches"] == 1 and g["c"]["status"] == "regenerate"
    g2 = mass.gate({"b": over}, {}, regenerated={"b"})
    assert g2["b"]["status"] == "fail"  # 作り直してもまだ合わなければ落とす


# ---- 割り振り ----

def test_plan_splits_batches_evenly_and_keeps_ratio():
    sources = [{"id": f"s{i}", "text": f"文{i}。"} for i in range(100)]
    plan = mass.plan(sources, n_free=30, generators=GENS, conv_size=15, free_size=10)
    conv = [b for b in plan if b["kind"] == "convert"]
    free = [b for b in plan if b["kind"] == "free"]
    assert sum(len(b["sources"]) for b in conv) == 100 and sum(b["n"] for b in free) == 30
    assert [s["id"] for b in conv for s in b["sources"]] == [s["id"] for s in sources]  # 全文を 1 回ずつ
    for kind in ("convert", "free"):
        c = Counter(b["generator"] for b in plan if b["kind"] == kind)
        assert set(c) <= set(GENS) and max(c.values()) - min(c.values()) <= 1
    per_gen = Counter()
    for b in plan:
        per_gen[b["generator"]] += len(b["sources"]) if b["kind"] == "convert" else b["n"]
    assert max(per_gen.values()) - min(per_gen.values()) <= 15
    assert len({b["id"] for b in plan}) == len(plan)
    assert all(b["topic"] for b in free)
    assert mass.plan(sources, n_free=30, generators=GENS, conv_size=15, free_size=10) == plan  # 固定シード


def test_prompt_is_the_same_for_any_generator_given_a_batch():
    pairs = [{"id": f"M003-{i:03d}", "standard": f"標{i}", "dialect": f"方{i}"} for i in range(30)]
    rules = [{"key": "k", "rule": "r", "sample": "a → b"}]
    b = {"id": "convert-0001", "kind": "convert", "generator": "codex", "sources": [{"id": "x", "text": "雨。"}], "n": 1}
    p1 = mass.prompt(b, rules, pairs)
    p2 = mass.prompt(dict(b, generator="gemma-4"), rules, pairs)
    assert p1 == p2 and "雨。" in p1
    f = {"id": "free-0001", "kind": "free", "generator": "codex", "sources": [], "n": 20, "topic": "天気"}
    pf = mass.prompt(f, rules, pairs)
    assert "20 文" in pf and "天気" in pf


def test_conversion_sources_are_mechanical(tmp_path):
    wiki = tmp_path / "w.txt"
    wiki.write_text("\n".join(["短い。", "これは十分な長さの普通の文です。", "Englishが入る文はだめです。",
                               "数字1が入る文もだめです。", "かっこ（括弧）がある文もだめです。",
                               "評価文と同じ文なので除外します。", "句点で終わらない普通の文です"]), encoding="utf-8")
    cpjd = tmp_path / "cpjd"
    cpjd.mkdir()
    (cpjd / "speaker-info.csv").write_text("speaker,dialect,parallel-common\nM003,oosaka-ben,common_set2.txt\n")
    (cpjd / "common_set1.txt").write_text("1: 標準語の文です。\n2: もう一つの文。\n", encoding="utf-8")
    src = mass.conversion_sources(cpjd, wiki, n_total=3, exclude={mass.norm("評価文と同じ文なので除外します。")})
    assert [s["id"] for s in src[:2]] == ["common_set1-1", "common_set1-2"]
    assert src[2] == {"id": "wiki50k-2", "text": "これは十分な長さの普通の文です。"}
    with pytest.raises(ValueError):
        mass.conversion_sources(cpjd, wiki, n_total=10, exclude=set())  # 足りなければ止める


# ---- 失敗型（規則） ----

@pytest.mark.parametrize("text,inp,reason", [
    ("雨が降っている。", "雨が降っている", "copy"),
    ("ほな行きまんねん。", None, "banned"),
    ("知っとう。", None, "banned"),
    ("以下の文を大阪弁に変換します。", None, "meta"),
    ("標準語: 雨や", None, "meta"),
    ("OK やで。", None, "ascii"),
    ("あ。", None, "length"),
    ("あ" * 61, None, "length"),
    ("雨やで、ほんまやで。", None, "yade"),
    ("東京駅。", None, "no_hiragana"),
])
def test_fail_types(text, inp, reason):
    assert reason in mass.fail_types(text, inp)


def test_good_sentence_has_no_fail_type():
    assert mass.fail_types("雨降ってるから傘持っていき。", "雨が降っているから傘を持っていきなさい。") == []


# ---- まとめ（失敗型・評価文・重複） ----

def batch_file(d, bid, gen, kind, lines, sources=None, status="ok"):
    b = {"id": bid, "generator": gen, "kind": kind, "status": status, "lines": lines, "model": f"m/{gen}",
         "prompt_id": f"c2-mass-{kind}-v2", "created_at": "2026-12-15T00:00:00Z",
         "sources": sources or [], "topic": None if kind == "convert" else "天気"}
    (d / f"{bid}.json").write_text(json.dumps(b, ensure_ascii=False), encoding="utf-8")


def test_build_filters_dedupes_and_keeps_provenance(tmp_path):
    d = tmp_path / "batches"
    d.mkdir()
    batch_file(d, "convert-0001", "codex", "convert", ["雨降ってるやん。", "行かへん。"],
               [{"id": "s1", "text": "雨が降っている。"}, {"id": "s2", "text": "行かない。"}])
    batch_file(d, "convert-0002", "gemma-4", "convert", ["雨降ってるやん", "見いひん。"],  # 1 行目は句点違いの重複
               [{"id": "s3", "text": "雨が降っている。"}, {"id": "s4", "text": "見ない。"}])
    batch_file(d, "free-0001", "gemma-4", "free", ["今日は会社休みや。", "ほな行きまんねん。", "ほんまやねん。"])
    batch_file(d, "convert-0003", "codex", "convert", ["x"], [{"id": "s5", "text": "y"}], status="discarded")
    out = tmp_path / "out"
    res = mass.build(d, out, eval_texts={mass.norm("今日は会社休みや。")})
    rows = {g: [json.loads(x) for x in (out / f"{g}.jsonl").read_text(encoding="utf-8").splitlines()]
            for g in ("codex", "gemma-4")}
    assert [r["text"] for r in rows["codex"]] == ["雨降ってるやん。", "行かへん。"]
    assert [r["text"] for r in rows["gemma-4"]] == ["見いひん。", "ほんまやねん。"]
    r = rows["codex"][0]
    assert r["source"] == "codex" and r["generator"] == "codex" and r["prompt_id"] == "c2-mass-convert-v2"
    assert r["meta"]["input_id"] == "s1" and r["meta"]["input"] == "雨が降っている。" and r["meta"]["model"] == "m/codex"
    assert rows["gemma-4"][0]["source"] == "open-llm" and rows["gemma-4"][1]["meta"]["topic"] == "天気"
    st = res["stats"]
    assert st["rejected"] == {"duplicate": 1, "eval_match": 1, "banned": 1}
    assert st["discarded_batches"] == 1 and st["kept"] == 4 and st["kept_by_generator"] == {"codex": 2, "gemma-4": 2}
    assert st["claude_records"] == 0
    rej = [json.loads(x) for x in (tmp_path / "out" / "rejected.jsonl").read_text(encoding="utf-8").splitlines()]
    assert len(rej) == 3 and {x["reason"][0] for x in rej} == {"duplicate", "eval_match", "banned"}


def test_build_refuses_claude_source(tmp_path):
    d = tmp_path / "batches"
    d.mkdir()
    batch_file(d, "free-0001", "claude", "free", ["ほんまやねん。"])
    with pytest.raises(ValueError):
        mass.build(d, tmp_path / "out", eval_texts=set())


# ---- バッチの実行（行数が合わなければ 1 回だけ作り直し、それでも合わなければ捨てる） ----

def test_run_batch_retries_once_then_discards(tmp_path):
    b = {"id": "convert-0001", "kind": "convert", "generator": "codex", "n": 2,
         "sources": [{"id": "s1", "text": "a"}, {"id": "s2", "text": "b"}], "topic": None}
    calls = []

    def short(text):
        calls.append(text)
        return "一行だけや"

    got = mass.run_batch(b, short, "PROMPT", work=tmp_path, model="m")
    assert got["status"] == "discarded" and len(calls) == 2 and got["attempts"] == [1, 1]
    assert (tmp_path / "raw" / "convert-0001-2.txt").exists()
    replies = iter(["一行", "一行目や\n二行目や"])
    got = mass.run_batch(dict(b, id="convert-0002"), lambda t: next(replies), "PROMPT", work=tmp_path, model="m")
    assert got["status"] == "ok" and got["lines"] == ["一行目や", "二行目や"] and got["attempts"] == [1, 2]
    saved = json.loads((tmp_path / "batches" / "convert-0002.json").read_text(encoding="utf-8"))
    assert saved["status"] == "ok" and saved["prompt_id"] == "c2-mass-convert-v2"


def test_pending_skips_finished_batches(tmp_path):
    plan = [{"id": "convert-0001", "generator": "codex"}, {"id": "convert-0002", "generator": "codex"},
            {"id": "free-0001", "generator": "gemma-4"}]
    (tmp_path / "batches").mkdir()
    (tmp_path / "batches" / "convert-0001.json").write_text(json.dumps({"status": "ok"}))
    assert [b["id"] for b in mass.pending(plan, "codex", tmp_path)] == ["convert-0002"]


# ---- Step 3 修正ラウンド 1: Wikipedia 由来は作業ディレクトリへ、評価文との部分一致、manifest ----

def test_build_writes_wikipedia_derived_rows_outside_the_repo(tmp_path):
    d = tmp_path / "batches"
    d.mkdir()
    batch_file(d, "convert-0001", "codex", "convert", ["雨降ってるやん。", "百科事典の文やねん。"],
               [{"id": "common_set1-1", "text": "雨が降っている。"}, {"id": "wiki50k-7", "text": "百科事典の文である。"}])
    batch_file(d, "free-0001", "codex", "free", ["ほんまやねん。"])
    out, work = tmp_path / "repo", tmp_path / "work"
    res = mass.build(d, out, eval_texts=set(), rejected_path=work / "rejected.jsonl", restricted_dir=work)
    repo_rows = [json.loads(x) for x in (out / "codex.jsonl").read_text(encoding="utf-8").splitlines()]
    wiki_rows = [json.loads(x) for x in (work / "codex_wiki.jsonl").read_text(encoding="utf-8").splitlines()]
    assert [r["meta"]["input_id"] for r in repo_rows] == ["common_set1-1", None]
    assert [r["meta"]["input_id"] for r in wiki_rows] == ["wiki50k-7"]
    assert set(wiki_rows[0]) == set(repo_rows[0])  # 同じ形式
    idx = json.loads((out / "codex_wiki_index.json").read_text(encoding="utf-8"))
    assert idx["count"] == 1 and idx["rows"][0]["input_id"] == "wiki50k-7"
    assert set(idx["rows"][0]) == {"input_id", "input_sha256", "text_sha256"}
    assert "百科" not in (out / "codex_wiki_index.json").read_text(encoding="utf-8")  # 文は入れない
    assert res["stats"]["kept_by_place"] == {"repo": 2, "work_only": 1}
    for f in out.iterdir():
        assert "百科" not in f.read_text(encoding="utf-8")


def test_build_refuses_wikipedia_rows_without_a_work_dir(tmp_path):
    d = tmp_path / "batches"
    d.mkdir()
    batch_file(d, "convert-0001", "codex", "convert", ["百科事典の文やねん。"], [{"id": "wiki50k-7", "text": "百科事典の文である。"}])
    with pytest.raises(ValueError, match="Wikipedia"):
        mass.build(d, tmp_path / "repo", eval_texts=set())
    with pytest.raises(ValueError, match="Wikipedia"):
        mass.build(d, tmp_path / "repo", eval_texts=set(), restricted_dir=tmp_path / "repo")  # 置き場が同じでも拒む


def test_eval_overlap_of_ten_or_more_characters_is_dropped():
    ev = {mass.norm("駅前のラーメン屋、水曜日は定休日や。")}
    grams = mass.eval_grams(ev)
    assert mass.eval_overlap("うちの駅前のラーメン屋水曜日は休みやねん", grams)  # 「駅前のラーメン屋水曜日」10 字以上
    assert not mass.eval_overlap("駅前のラーメン屋に行くねん", grams)  # 「駅前のラーメン屋」は 8 字
    d_rows = ["うちの駅前のラーメン屋、水曜日は休みやねん。", "駅前のラーメン屋に行くねん。"]
    assert mass.EVAL_OVERLAP_CHARS == 10
    assert [mass.eval_overlap(t, grams) for t in d_rows] == [True, False]


def test_build_drops_eval_overlap(tmp_path):
    d = tmp_path / "batches"
    d.mkdir()
    batch_file(d, "free-0001", "codex", "free", ["うちの駅前のラーメン屋、水曜日は休みやねん。", "ほんまやねん。"])
    res = mass.build(d, tmp_path / "out", eval_texts={mass.norm("駅前のラーメン屋、水曜日は定休日や。")})
    assert res["stats"]["rejected"] == {"eval_overlap": 1} and res["stats"]["kept"] == 1
