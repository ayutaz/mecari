# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
import json
from pathlib import Path

import pytest

from keihan_tools.eval_sentences import (
    build_entries,
    build_gold,
    label_phrases,
    load_sentences,
    mcorpus_phrases,
    mcorpus_starts,
    mcorpus_to_pitch,
    phrase_pitch,
    pitch_to_mcorpus,
    split_morae,
)
from keihan_tools.review_items import make_items

ROOT = Path(__file__).resolve().parents[4]
EVAL = ROOT / "data" / "keihan" / "eval"
ITEMS = ROOT / "tools" / "keihan" / "review" / "review_items.eval_sentence.jsonl"


# ---------------------------------------------------------------- 拍と高低
def test_split_morae_keeps_small_kana_and_special_morae():
    assert split_morae("きょーわ") == ["きょ", "ー", "わ"]
    assert split_morae("こんぴゅーたー") == ["こ", "ん", "ぴゅ", "ー", "た", "ー"]
    assert split_morae("なっ") == ["な", "っ"]


@pytest.mark.parametrize("m,low,k,expected", [
    (3, False, 0, "HHH"),   # 高起平板
    (3, False, 1, "HLL"),
    (4, False, 3, "HHHL"),
    (3, True, 0, "LLH"),    # 低起平板は句の最後の拍で上がる
    (1, True, 0, "L"),      # 1 拍の低起平板は上がりを付けない
    (3, True, 2, "LHL"),    # 低起で核 2
    (3, True, 3, "LLH"),    # 低起で核が句末（低起平板と同じ見た目）
])
def test_phrase_pitch(m, low, k, expected):
    assert phrase_pitch(m, low, k) == expected


def test_phrase_pitch_low_onset_nucleus_1_is_invalid():
    with pytest.raises(ValueError):
        phrase_pitch(3, True, 1)


def test_mcorpus_phrases_and_pitch():
    line = "今日(^きょ!ー)は(わ)ほんま(^Lほんま)に(に)。{sil-m}"
    moras, pitch = mcorpus_to_pitch(line)
    assert moras == ["きょ", "ー", "わ", "ほ", "ん", "ま", "に"]
    assert mcorpus_phrases(line) == [(0, 3, False, 1), (3, 4, True, 0)]
    assert mcorpus_starts(line) == [0, 3]
    assert pitch == "HLL" + "LLLH"


def test_mcorpus_nucleus_on_special_mora_and_underscore():
    assert mcorpus_phrases("管理(^Lか!んり)") == [(0, 3, True, 1)]
    assert mcorpus_phrases("管理(^Lかん!り)") == [(0, 3, True, 2)]
    assert mcorpus_phrases("帰ら(^かえら_2)") == [(0, 3, False, 2)]


# ---------------------------------------------------------------- 句ごとの判定（確認者の区切り＋高低だけを使う）
def test_label_phrases_uses_given_starts_only():
    ph = label_phrases("HHLLLH", [0, 3])
    assert [(p["start"], p["m"], p["low"], p["nucleus"]) for p in ph] == [(0, 3, False, 2), (3, 3, True, 0)]
    # 句末が H で下がらない句は 平板／句末核 のどちらとも読める
    assert [p["ambiguous"] for p in ph] == [False, True]


@pytest.mark.parametrize("seg,low,nuc,amb", [
    ("HHH", False, 0, True),
    ("H", False, 0, True),
    ("HLL", False, 1, False),
    ("LLL", True, 0, False),
    ("L", True, 0, False),
    ("LLH", True, 0, True),
    ("LHL", True, 2, False),
    ("LHHL", True, 3, False),   # 低起の上がり目は早くてもよい。下がる直前の H が核
])
def test_label_single_phrase(seg, low, nuc, amb):
    (p,) = label_phrases(seg, [0])
    assert (p["low"], p["nucleus"], p["ambiguous"], p["rise_after_fall"]) == (low, nuc, amb, False)


def test_rise_after_fall_is_flagged_not_split():
    (p,) = label_phrases("HLLH", [0])
    assert (p["nucleus"], p["rise_after_fall"]) == (1, True)


def test_bad_starts_rejected():
    for starts in ([1], [0, 6], [0, -1], []):
        with pytest.raises(ValueError):
            label_phrases("HHLLLH", starts)
    assert [p["start"] for p in label_phrases("HHLLLH", [3, 0, 3])] == [0, 3]  # 並べ替え・重複除去


# ---------------------------------------------------------------- 高低＋区切り → mcorpus
B0 = "今日(^きょ!ー)は(わ)会社(^かいしゃ)休み(^やす!み)や(や)。{sil-m}"


def test_unchanged_pitch_and_starts_keep_line_except_ambiguous_final():
    moras, pitch = mcorpus_to_pitch(B0)
    assert pitch_to_mcorpus(B0, pitch, mcorpus_starts(B0)) == B0
    # 句末核は 平板 として書く（どちらとも読めるので。採点側は gold_pitch.jsonl で両方を許す）
    assert pitch_to_mcorpus("橋(^はし!)", "HH", [0]) == "橋(^はし)"
    assert pitch_to_mcorpus("雨(^Lあめ!)", "LH", [0]) == "雨(^Lあめ)"


def test_user_starts_replace_b0_starts():
    # B0 の句頭（会社・休み）を消して 1 句にし、休み の途中（す）に句頭を足す
    out = pitch_to_mcorpus(B0, "HLL" + "LLLL" + "HHL", [0, 3, 7])
    assert out == "今日(^きょ!ー)は(わ)会社(^Lかいしゃ)休み(や ^すみ!)や(や)。{sil-m}"
    assert mcorpus_starts(out) == [0, 3, 7]


def test_fall_then_low_onset_phrase_is_not_misread():
    # HHL|LLH は [HHL][LLH]（下がり・上がりで推測しない）
    out = pitch_to_mcorpus("あめが(^あめが)ふるよ(ふるよ)", "HHLLLH", [0, 3])
    assert out == "あめが(^あめ!が)ふるよ(^Lふるよ)"


def test_corrected_register_and_nucleus():
    new = "LHL" + "LLH" + "HHLL"
    out = pitch_to_mcorpus(B0, new, mcorpus_starts(B0))
    assert out == "今日(^Lきょー!)は(わ)会社(^Lかいしゃ)休み(^やす!み)や(や)。{sil-m}"


def test_bad_pitch_rejected():
    with pytest.raises(ValueError):
        pitch_to_mcorpus(B0, "HHL", [0])  # 長さ違い
    with pytest.raises(ValueError):
        pitch_to_mcorpus("橋(^はし)", "HX", [0])


# ---------------------------------------------------------------- 文ファイルと項目
def _sent(i, text="今日は会社休みや。", **kw):
    d = {"id": f"ce{i:03d}", "text": text, "tags": ["final_ya"], "source": "claude", "train_forbidden": True}
    d.update(kw)
    return d


def _write(tmp_path, rows):
    p = tmp_path / "s.jsonl"
    p.write_text("".join(json.dumps(r, ensure_ascii=False) + "\n" for r in rows), encoding="utf-8")
    return p


def test_load_sentences_requires_claude_markers(tmp_path):
    assert len(load_sentences(_write(tmp_path, [_sent(1), _sent(2)]))) == 2
    for bad in ({"source": "cpjd"}, {"train_forbidden": False}, {"tags": []}):
        with pytest.raises(ValueError):
            load_sentences(_write(tmp_path, [_sent(1, **bad)]))
    with pytest.raises(ValueError):  # id の重複
        load_sentences(_write(tmp_path, [_sent(1), _sent(1)]))


def test_build_entries_checks_reading_and_carries_b0_and_starts():
    sents = [_sent(1, reading="きょーわかいしゃやすみや")]
    e = build_entries(sents, [B0])[0]
    assert e["text"] == "今日は会社休みや。"
    assert e["moras"] == split_morae("きょーわかいしゃやすみや")
    assert e["candidates"] == [{"generator": "b0", "pitch": "HLLHHHHHLL"}]
    assert e["meta"]["sid"] == "ce001" and e["meta"]["b0"] == B0
    assert e["meta"]["starts"] == [0, 3, 6]
    with pytest.raises(ValueError):  # 読みが B0 と違う
        build_entries([_sent(1, reading="きょうわかいしゃやすみや")], [B0])
    with pytest.raises(ValueError):  # 行数違い
        build_entries(sents, [B0, B0])


def _items():
    sents = [_sent(1), _sent(2, text="雨が降る。")]
    b0 = [B0, "雨(^あめ)が(が)降る(ふる)。{sil-m}"]
    return make_items("eval_sentence", build_entries(sents, b0))


def test_build_gold_from_results_uses_user_starts():
    items = _items()
    results = [
        {"id": items[0]["id"], "verdict": "ok", "corrected": None, "note": ""},
        {"id": items[1]["id"], "verdict": "ng", "corrected": "HLLHL", "starts": [0, 3], "note": "降る は別の句"},
    ]
    lines, texts, records, warnings = build_gold(items, results)
    assert lines == [B0, "雨(^あ!め)が(が)降る(^ふ!る)。{sil-m}"]
    assert texts == ["今日は会社休みや。", "雨が降る。"]
    assert records[1] == {"id": "ce002", "text": "雨が降る。", "moras": ["あ", "め", "が", "ふ", "る"],
                          "pitch": "HLLHL", "starts": [0, 3], "ambiguous_final": []}
    # ok は表示どおり（B0 の区切り・高低）。会社 の句（HHH）は句末核とも読める
    assert records[0]["starts"] == [0, 3, 6] and records[0]["ambiguous_final"] == [1]
    assert any("降る は別の句" in w for w in warnings)  # メモは必ず人が読む


def test_ok_result_with_starts_uses_them():
    items = _items()
    results = [
        {"id": items[0]["id"], "verdict": "ok", "corrected": None, "starts": [0, 3, 6], "note": ""},
        {"id": items[1]["id"], "verdict": "ok", "corrected": None, "starts": [0], "note": ""},
    ]
    _, _, records, _ = build_gold(items, results)
    assert records[1]["starts"] == [0] and records[1]["pitch"] == "HHHHH"


def test_ng_without_starts_is_rejected():
    items = _items()
    ok0 = {"id": items[0]["id"], "verdict": "ok", "corrected": None, "note": ""}
    with pytest.raises(ValueError):
        build_gold(items, [ok0, {"id": items[1]["id"], "verdict": "ng", "corrected": "HLLHL", "note": ""}])


def test_rise_after_fall_inside_phrase_is_warned():
    items = _items()
    results = [
        {"id": items[0]["id"], "verdict": "ok", "corrected": None, "note": ""},
        {"id": items[1]["id"], "verdict": "ng", "corrected": "HLLHL", "starts": [0], "note": ""},
    ]
    lines, _, _, warnings = build_gold(items, results)
    assert lines[1] == "雨(^あ!め)が(が)降る(ふる)。{sil-m}"
    assert any("下がった後にまた上がっている" in w for w in warnings)


def test_build_gold_requires_all_unless_partial():
    items = _items()
    results = [{"id": items[0]["id"], "verdict": "ok", "corrected": None, "note": ""}]
    with pytest.raises(ValueError):
        build_gold(items, results)
    lines, texts, records, _ = build_gold(items, results, allow_partial=True)
    assert lines == [B0] and texts == ["今日は会社休みや。"] and len(records) == 1


def test_build_gold_rejects_unknown_ids_and_bad_corrections():
    items = _items()
    ok0 = {"id": items[0]["id"], "verdict": "ok", "corrected": None, "note": ""}
    with pytest.raises(ValueError):
        build_gold(items, [ok0, {"id": "word-0001", "verdict": "ok", "corrected": None, "note": ""}], allow_partial=True)
    with pytest.raises(ValueError):
        build_gold(items, [ok0, {"id": items[1]["id"], "verdict": "ng", "corrected": "HL", "starts": [0], "note": ""}])
    with pytest.raises(ValueError):
        build_gold(items, [ok0, {"id": items[1]["id"], "verdict": "maybe", "corrected": None, "note": ""}])


def test_ng_without_change_is_warned():
    items = _items()
    b0pitch = items[1]["candidates"][0]["pitch"]
    results = [
        {"id": items[0]["id"], "verdict": "ok", "corrected": None, "note": ""},
        {"id": items[1]["id"], "verdict": "ng", "corrected": b0pitch, "starts": [0], "note": ""},
    ]
    _, _, _, warnings = build_gold(items, results)
    assert any("変えていない" in w for w in warnings)


# ---------------------------------------------------------------- 実ファイル（コミット済みの評価文・B0・確認項目）
def _jsonl(p):
    return [json.loads(ln) for ln in p.read_text(encoding="utf-8").splitlines() if ln.strip()]


def test_real_files_are_consistent():
    sents = load_sentences(EVAL / "claude_eval_sentences.jsonl")
    b0 = [ln for ln in (EVAL / "claude_eval_b0.mcorpus").read_text(encoding="utf-8").splitlines() if ln.strip()]
    items = _jsonl(ITEMS)
    assert len(sents) == len(b0) == len(items) == 100
    assert sum("今日" in s["text"] for s in sents) == 2
    for s, ln, it in zip(sents, b0, items):
        moras, pitch = mcorpus_to_pitch(ln)
        assert it["kind"] == "eval_sentence" and it["text"] == s["text"]
        assert it["meta"]["sid"] == s["id"] and it["meta"]["b0"] == ln
        assert it["candidates"][0]["pitch"] == pitch
        assert it["meta"]["moras"] == moras and "".join(moras) == s["reading"]
        assert it["meta"]["starts"] == mcorpus_starts(ln)
        assert 8 <= len(moras) <= 25


def test_real_b0_round_trip_100_lines():
    b0 = [ln for ln in (EVAL / "claude_eval_b0.mcorpus").read_text(encoding="utf-8").splitlines() if ln.strip()]
    assert len(b0) == 100
    for ln in b0:
        _, pitch = mcorpus_to_pitch(ln)
        starts = mcorpus_starts(ln)
        out = pitch_to_mcorpus(ln, pitch, starts)
        ph = label_phrases(pitch, starts)
        # 区切り・高低は同じ。核は 句末核→平板 になる句（ambiguous）以外は同じ
        expected = [(s, m, low, 0 if p["ambiguous"] else k)
                    for (s, m, low, k), p in zip(mcorpus_phrases(ln), ph)]
        assert mcorpus_phrases(out) == expected, ln
        assert mcorpus_to_pitch(out)[1] == pitch
