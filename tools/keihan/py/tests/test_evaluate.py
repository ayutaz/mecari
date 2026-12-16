# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
import pytest

from keihan_tools.evaluate import (
    word_key,
    baseline_b0,
    baseline_b1,
    parse_mcorpus_line,
    phrase_accuracy,
    tokyo_from_mcorpus_line,
    word_accuracy,
)
from keihan_tools.wiktionary import Pair

RULES = {
    ("2", "heiban"): "H0", ("2", "atamadaka"): "H1", ("2", "odaka"): "H1", ("2", "nakadaka"): "H1",
    ("3", "heiban"): "L0", ("3", "atamadaka"): "H1", ("3", "nakadaka"): "H0", ("3", "odaka"): "L2",
    ("1", "heiban"): "H0", ("1", "atamadaka"): "H0", ("1", "nakadaka"): "H0", ("1", "odaka"): "H0",
    ("4+", "heiban"): "H0", ("4+", "atamadaka"): "H1", ("4+", "nakadaka"): "H0", ("4+", "odaka"): "H0",
}


def test_word_accuracy_register_nucleus_full():
    gold = {"a": "H0", "b": "L2", "c": "H1", "d": "L0"}
    pred = {"a": "H0", "b": "H2", "c": "L0", "d": "L0"}  # b: 核だけ一致 / c: 高低も核も違う
    s = word_accuracy(pred, gold)
    assert s.n == 4
    assert s.full == pytest.approx(2 / 4)       # a, d
    assert s.register == pytest.approx(2 / 4)   # a, d（b, c は H/L が違う）
    assert s.nucleus == pytest.approx(3 / 4)    # a, b, d


def test_word_accuracy_missing_pred_is_wrong():
    s = word_accuracy({"a": "H0"}, {"a": "H0", "b": "H1"})
    assert (s.n, s.full) == (2, 0.5)


def test_parse_mcorpus_line_basic():
    ph, total = parse_mcorpus_line("保護(^ほ!ご)いろ(い!ろ)。{sil-m}")
    assert total == 4
    assert [(p.start, p.low, p.nucleus) for p in ph] == [(0, False, 1)]  # 2 語目は ^ なしで同じ句に続く


def test_parse_mcorpus_line_low_onset_and_phrases():
    ph, total = parse_mcorpus_line("A(^Lあ ^いう!)B(えお)")
    # ^Lあ: 句 0 低始まり核なし / ^いう!: 句 1 (開始 1) 核 2 / えお は句 1 の続き
    assert [(p.start, p.low, p.nucleus) for p in ph] == [(0, True, 0), (1, False, 2)]
    assert total == 5


def test_parse_underscore_accent_marker():
    ph, _ = parse_mcorpus_line("X(^さくら_2)")
    assert ph[0].nucleus == 2


def test_tokyo_from_mcorpus_line():
    assert tokyo_from_mcorpus_line("保護(^ほ!ご)") == (2, 1, 1)
    assert tokyo_from_mcorpus_line("はし(^はし)") == (2, 0, 1)
    assert tokyo_from_mcorpus_line("東京(^とーきょー)大学(だ!いがく)") == (8, 5, 1)


GOLD = ["あ(^Lあい!う)え(^おか)"]


def test_phrase_perfect():
    s = phrase_accuracy(GOLD, GOLD)
    assert (s.boundary_f1, s.register_acc, s.nucleus_acc, s.full_acc, s.sentence_exact) == (1, 1, 1, 1, 1)


def test_phrase_low_onset_only_reduces_register():
    pred = ["あ(^あい!う)え(^おか)"]
    s = phrase_accuracy(pred, GOLD)
    assert s.boundary_f1 == 1 and s.nucleus_acc == 1
    assert s.register_acc == pytest.approx(0.5)
    assert s.full_acc == pytest.approx(0.5)
    assert s.sentence_exact == 0


def test_phrase_nucleus_only_reduces_nucleus():
    pred = ["あ(^Lあい う)え(^お!か)"]  # 句 0 は核なし(gold は 2)、句 1 は核 1 (gold なし)
    s = phrase_accuracy(pred, GOLD)
    assert s.boundary_f1 == 1 and s.register_acc == 1
    assert s.nucleus_acc == 0
    assert s.full_acc == 0


def test_phrase_boundary_difference():
    pred = ["あ(^Lあい!う お)え(か)"]  # 句 1 の始まりが無い
    s = phrase_accuracy(pred, GOLD)
    assert s.boundary_f1 < 1
    assert s.sentence_exact == 0


def test_phrase_line_count_mismatch():
    with pytest.raises(ValueError):
        phrase_accuracy(GOLD, GOLD + GOLD)


def _pairs():
    return [
        Pair("はし", 2, 0, "H0", "橋"),
        Pair("さくら", 3, 0, "L0", "桜"),
        Pair("いのち", 3, 2, "H0", "命"),
    ]


def test_baseline_b0_uses_predicted_tokyo_not_gold():
    pairs = _pairs()
    # モデルが 全て頭高と予測 → 2 拍 H1, 3 拍 H1
    pred_tokyo = {word_key(p): (p.morae, 1) for p in pairs}
    out = baseline_b0(pairs, RULES, pred_tokyo)
    assert sorted(out.values()) == ["H1", "H1", "H1"]


def test_baseline_b1_looks_up_train_only_and_equals_b0_on_heldout():
    pairs = _pairs()
    pred_tokyo = {word_key(p): (p.morae, 1) for p in pairs}
    train = [Pair("はし", 2, 0, "L0", "橋")]  # 同じ語が train 側にあれば辞書値を使う
    b0 = baseline_b0(pairs, RULES, pred_tokyo)
    b1 = baseline_b1(pairs, RULES, pred_tokyo, train)
    key = "橋\tはし\t0\tH0"
    assert b1[key] == "L0" and b0[key] != "L0"
    # train に無い語は B0 と同じ
    assert {k: v for k, v in b1.items() if k != key} == {k: v for k, v in b0.items() if k != key}
    assert baseline_b1(pairs, RULES, pred_tokyo, []) == b0


# ---------------------------------------------------------------- 修正ラウンド 1
from keihan_tools import evaluate as ev  # noqa: E402
from keihan_tools.evaluate import convert_mcorpus_to_keihan, tokyo_from_mcorpus_line as _tfm  # noqa: E402


def test_convert_heiban_phrase_uses_rule_label():
    assert convert_mcorpus_to_keihan("桜(^さくら)", RULES) == "桜(^Lさくら)"  # 3 拍平板 -> L0


def test_convert_odaka_to_low_with_nucleus():
    assert convert_mcorpus_to_keihan("桜(^さくら!)", RULES) == "桜(^Lさく!ら)"  # 3 拍尾高 -> L2


def test_convert_multi_word_phrase_and_pause_kept():
    # 2 語 4 拍の中高 (核 3) -> 4+ 中高 H0。核の印が消える。ポーズは残る
    assert convert_mcorpus_to_keihan("あい(^あい)うえ(う!え){sil-m}", RULES) == "あい(^あい)うえ(うえ){sil-m}"
    # 頭高 (4 拍) -> H1: 核は 1 拍目、複数単位をまたぐ位置に付く
    assert convert_mcorpus_to_keihan("あい(^あ!い)うえ(うえ)", RULES) == "あい(^あ!い)うえ(うえ)"


def test_convert_multiple_phrases_and_small_kana():
    out = convert_mcorpus_to_keihan("きゃく(^きゃ!く)さくら(^さくら)", RULES)
    # 1 句目: 2 拍頭高 H1 -> きゃ!く（小書きかなの後ろに印）、2 句目: 3 拍平板 L0
    assert out == "きゃく(^きゃ!く)さくら(^Lさくら)"


def test_convert_lexicon_only_for_single_word_phrase():
    lex = {("桜", "さくら"): "H1"}
    assert convert_mcorpus_to_keihan("桜(^さくら)", RULES, lex) == "桜(^さ!くら)"
    # 2 語で 1 句なら辞書引きしない
    assert convert_mcorpus_to_keihan("桜(^さくら)が(が)", RULES, lex) == "桜(^さくら)が(が)"
    assert convert_mcorpus_to_keihan("桜(^さくら)", RULES, {}) == "桜(^Lさくら)"


def test_converted_output_scores_with_phrase_accuracy():
    gold = ["桜(^Lさくら)いろ(^い!ろ)"]
    pred = [convert_mcorpus_to_keihan("桜(^さくら)いろ(^い!ろ)", RULES)]
    s = phrase_accuracy(pred, gold)
    assert s.full_acc == 1 and s.sentence_exact == 1


def test_mcorpus_baselines_b0_b1():
    lines = ["桜(^さくら)"]
    assert ev.baseline_b0_mcorpus(lines, RULES) == ["桜(^Lさくら)"]
    assert ev.baseline_b1_mcorpus(lines, RULES, [Pair("さくら", 3, 0, "H1", "桜")]) == ["桜(^さ!くら)"]


def test_predict_tokyo_uses_predicted_morae(monkeypatch):
    monkeypatch.setattr(ev, "run_public_model", lambda s, m, b: ["橋(^は!し)あ(あ)"])
    p = Pair("はし", 2, 1, "H1", "橋")  # 正解の読みは 2 拍、予測は 3 拍
    pred, stat = ev.predict_tokyo([p])
    assert pred[word_key(p)] == (3, 1)
    assert stat["reading_mismatch"] == 1


def test_tokyo_nucleus_from_phrase_containing_it():
    assert _tfm("A(^あい ^うえ!お)") == (5, 4, 2)  # 核を含む 2 句目、語頭からの絶対位置
    assert _tfm("A(^あ!い ^うえお)") == (5, 1, 2)
    assert _tfm("A(^あい ^うえお)") == (5, 0, 2)


def test_split_output_checks_line_count_before_truncating():
    with pytest.raises(RuntimeError):
        ev._split_output("a\nb\nc\n", 2)
    assert ev._split_output("a\nb\n", 2) == ["a", "b"]


# ---------------------------------------------------------------- B4b
import json  # noqa: E402

from keihan_tools.evaluate import ambiguous_from_gold_pitch, mora_pitch_acc  # noqa: E402

G2 = ["あ(^あいう)え(^Lおか)"]  # 句 0 は 3 拍平板（平板と句末核が曖昧）、句 1 は 2 拍低起


def test_ambiguous_phrase_accepts_zero_or_final_nucleus():
    amb = {0: {0}}
    for pred in ("あ(^あいう)え(^Lおか)", "あ(^あい う!)え(^Lおか)".replace(" ", ""), "あ(^あいう!)え(^Lおか)"):
        s = phrase_accuracy([pred], G2, amb)
        assert s.nucleus_acc == 1 and s.full_acc == 1 and s.sentence_exact == 1, pred
    # 中間の核は不正解
    s = phrase_accuracy(["あ(^あい!う)え(^Lおか)"], G2, amb)
    assert s.nucleus_acc == pytest.approx(0.5) and s.sentence_exact == 0


def test_non_ambiguous_phrase_scored_strictly():
    amb = {0: {0}}
    # 句 1（曖昧でない）の核を末尾にすると不正解
    s = phrase_accuracy(["あ(^あいう)え(^Lお!か)"], G2, amb)
    assert s.nucleus_acc == pytest.approx(0.5) and s.sentence_exact == 0
    # 曖昧は別の文の句番号。この文には効かない
    s = phrase_accuracy(["あ(^あいう!)え(^Lおか)"], G2, {1: {0}})
    assert s.nucleus_acc == pytest.approx(0.5)


def test_phrase_accuracy_unchanged_without_ambiguous():
    pred = ["あ(^あいう!)え(^Lおか)"]
    assert phrase_accuracy(pred, G2) == phrase_accuracy(pred, G2, None) == phrase_accuracy(pred, G2, {})
    assert phrase_accuracy(pred, G2).nucleus_acc == pytest.approx(0.5)


def _gp(tmp_path, rows):
    p = tmp_path / "gp.jsonl"
    p.write_text("\n".join(json.dumps(r, ensure_ascii=False) for r in rows) + "\n", encoding="utf-8")
    return str(p)


def test_mora_pitch_acc_known_examples(tmp_path):
    gp = _gp(tmp_path, [
        {"id": "a", "moras": list("あいうえお"), "pitch": "HLLLH", "starts": [0, 4], "ambiguous_final": []},
    ])
    # 句 0 は高起 核 1 の 4 拍 HLLL、句 1 は 1 拍の高起 H
    GM = ["あいうえ(^あ!いうえ)お(^お)"]
    s = mora_pitch_acc(["あいうえ(^あ!いうえ)お(^お)"], gp, GM)
    assert s.mora_pitch_acc == 1 and s.n_moras == 5 and s.n_length_mismatch == 0
    # 句 0 を低起核 2 (LH LL) にすると 5 拍中 H/L が 2 拍ずれる（HLLLH vs LHLLH）
    s = mora_pitch_acc(["あいうえ(^Lあい!うえ)お(^お)"], gp, GM)
    assert s.mora_pitch_acc == pytest.approx(3 / 5)


def test_mora_pitch_acc_length_mismatch(tmp_path):
    gp = _gp(tmp_path, [
        {"id": "a", "moras": list("あい"), "pitch": "HL", "starts": [0], "ambiguous_final": []},
        {"id": "b", "moras": list("うえ"), "pitch": "HH", "starts": [0], "ambiguous_final": [0]},
    ])
    s = mora_pitch_acc(["あいう(^あ!いう)", "うえ(^うえ)"], gp, ["あい(^あ!い)", "うえ(^うえ)"])
    assert s.n_length_mismatch == 1
    assert s.n_moras == 4  # 不一致文の拍も分母に入る（全拍が不一致扱い）
    assert s.mora_pitch_acc == pytest.approx(2 / 4)


def test_ambiguous_from_gold_pitch(tmp_path):
    gp = _gp(tmp_path, [
        {"id": "a", "moras": ["あ"], "pitch": "H", "starts": [0], "ambiguous_final": []},
        {"id": "b", "moras": ["あ"], "pitch": "H", "starts": [0], "ambiguous_final": [0]},
    ])
    assert ambiguous_from_gold_pitch(gp, ["あ(^あ)", "あ(^あ)"]) == {1: {0}}


def test_gold_pitch_order_mismatch_detected(tmp_path):
    rows = [
        {"id": "a", "moras": list("あい"), "pitch": "HL", "starts": [0], "ambiguous_final": []},
        {"id": "b", "moras": list("うえお"), "pitch": "HHH", "starts": [0], "ambiguous_final": [0]},
    ]
    gold = ["あい(^あ!い)", "うえお(^うえお)"]
    ok = _gp(tmp_path, rows)
    assert ambiguous_from_gold_pitch(ok, gold) == {1: {0}}
    swapped = tmp_path / "sw.jsonl"
    swapped.write_text("\n".join(json.dumps(r, ensure_ascii=False) for r in reversed(rows)) + "\n", encoding="utf-8")
    with pytest.raises(ValueError, match="id=b"):
        ambiguous_from_gold_pitch(str(swapped), gold)
    with pytest.raises(ValueError, match="行 1"):
        mora_pitch_acc(gold, str(swapped), gold)


def test_gold_pitch_pitch_length_mismatch_detected(tmp_path):
    gp = _gp(tmp_path, [{"id": "x", "moras": list("あい"), "pitch": "HLL", "starts": [0], "ambiguous_final": []}])
    with pytest.raises(ValueError, match="id=x"):
        ambiguous_from_gold_pitch(gp, ["あい(^あ!い)"])


def test_ambiguous_phrase_number_out_of_range(tmp_path):
    gp = _gp(tmp_path, [{"id": "x", "moras": list("あい"), "pitch": "HH", "starts": [0], "ambiguous_final": [1]}])
    with pytest.raises(ValueError, match="id=x"):
        ambiguous_from_gold_pitch(gp, ["あい(^あい)"])


# ---------------------------------------------------------------- 公開モデルのパス（環境変数）
def test_default_model_requires_env(monkeypatch, tmp_path):
    monkeypatch.delenv(ev.MODEL_ENV, raising=False)
    with pytest.raises(RuntimeError, match=ev.MODEL_ENV):
        ev.default_model()
    model = tmp_path / "public.bin"
    model.write_bytes(b"")
    monkeypatch.setenv(ev.MODEL_ENV, str(model))
    assert ev.default_model() == str(model)


def test_default_model_requires_existing_file(monkeypatch, tmp_path):
    missing = tmp_path / "no_such_model.bin"
    monkeypatch.setenv(ev.MODEL_ENV, str(missing))
    with pytest.raises(RuntimeError) as e:
        ev.default_model()
    assert str(missing) in str(e.value) and ev.MODEL_ENV in str(e.value)


def test_run_public_model_without_model_fails_clearly(monkeypatch):
    monkeypatch.delenv(ev.MODEL_ENV, raising=False)
    with pytest.raises(RuntimeError, match=ev.MODEL_ENV):
        ev.run_public_model(["あ"])


def test_cli_without_model_exits_with_message(monkeypatch, capsys, tmp_path):
    monkeypatch.delenv(ev.MODEL_ENV, raising=False)
    with pytest.raises(SystemExit) as e:
        ev.main(["phrase-baseline", "--input", str(tmp_path / "in.txt"), "--out", str(tmp_path / "out.mcorpus")])
    assert e.value.code == 2
    assert ev.MODEL_ENV in capsys.readouterr().err


def test_parse_mcorpus_line_skips_escaped_brackets():
    from keihan_tools.evaluate import parse_mcorpus_line
    ph, total = parse_mcorpus_line(r"A(^え!ー) \({sil-s}B(^び!ー)\){sil-s} C(^し!ー)")
    assert len(ph) == 3 and total == 6
    ph, total = parse_mcorpus_line(r"\(x\)(^かっこ)")  # エスケープした括弧の中身は読みではない
    assert len(ph) == 1 and total == 3


def test_convert_keeps_escaped_empty_brackets():
    from keihan_tools.evaluate import convert_mcorpus_to_keihan
    out = convert_mcorpus_to_keihan(r"河口(^かこー)\({sil-s}\){sil-s}。{sil-m}", {})
    assert out.endswith(r")\({sil-s}\){sil-s}。{sil-m}")


def test_token_surface_drops_markup_and_unescapes():
    from keihan_tools.evaluate import token_surface

    assert token_surface("、{sil-m}会社") == "会社"
    assert token_surface("会社") == "会社"
    assert token_surface("a\\}b") == "a}b"  # エスケープした } で切らない
    assert token_surface("{sil-s}\\(") == "("
    assert token_surface("「{}\\{x\\}") == "{x}"


def test_convert_lexicon_lookup_with_escaped_brace_in_surface():
    lex = {("a}b", "えーびー"): "H1"}
    out = convert_mcorpus_to_keihan("a\\}b(^えーびー)", RULES, lex)
    assert out == "a\\}b(^え!ーびー)"
