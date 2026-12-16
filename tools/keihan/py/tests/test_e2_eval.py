# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
from keihan_tools.e2_eval import (keihan_label_from_mcorpus_line, ltsv_sentences, parse_fallbacks,
                                  structural_checks)

LTSV = """surface:雨\tpron:^Lあめ!\tlow_onset:true\tpitch:LH
surface:が\tpron:>が\tlow_onset:true\tpitch:L
surface:降る\tpron:^Lふる\tlow_onset:true\tpitch:LH
surface:。\tpron:sil-m

surface:今日\tpron:^きょ!ー\tlow_onset:false\tpitch:HL
surface:は\tpron:>わ\tlow_onset:false\tpitch:L
surface:。\tpron:sil-m

"""
MCORPUS = ["雨(^Lあめ!)が(が)降る(^Lふる)。{sil-m}", "今日(^きょ!ー)は(わ)。{sil-m}"]

STDERR = """W1216 01:15:26.755077  265785 mecari_analyze_main.cc:364] Two-stage: sentence 3 fell back to rule-converted accents: stage 2 differs from stage 1: token 0: x
W1216 01:15:26.755077  265785 mecari_analyze_main.cc:364] Two-stage: sentence 1 fell back to rule-converted accents: stage 2 failed
W1216 01:15:26.872308  265776 mecari_analyze_main.cc:383] Two-stage: 2 of 3 sentences fell back to rule-converted accents
"""


def test_label_from_single_word_line():
    assert keihan_label_from_mcorpus_line("雨(^Lあめ!)。{sil-m}") == "L2"
    assert keihan_label_from_mcorpus_line("今日(^きょ!ー)") == "H1"
    assert keihan_label_from_mcorpus_line("桜(^さくら)") == "H0"
    assert keihan_label_from_mcorpus_line("箸(^Lはし)") == "L0"


def test_label_uses_first_register_and_first_nucleus_absolute():
    # 句が割れた語: 式は最初の句、核は核を持つ最初の句の語頭からの位置
    assert keihan_label_from_mcorpus_line("東京(^とーきょー)都(^Lと!)") == "H5"
    assert keihan_label_from_mcorpus_line("") is None


def test_parse_fallbacks():
    fb = parse_fallbacks(STDERR)
    assert fb == {3: "stage 2 differs from stage 1: token 0: x", 1: "stage 2 failed"}


def test_ltsv_sentences_split_on_blank_lines():
    s = ltsv_sentences(LTSV)
    assert len(s) == 2
    assert s[0][0]["surface"] == "雨" and s[1][1]["pron"] == ">わ"


def test_structural_checks_clean():
    r = structural_checks(MCORPUS, LTSV, {})
    assert r["n_sentences"] == 2
    assert r["n_phrases"] == 3 and r["n_low_phrases"] == 2
    assert r["n_l1"] == 0
    assert r["n_register_inconsistent"] == 0
    assert r["n_pitch_mismatch"] == 0
    assert r["n_fallback"] == 0


def test_structural_checks_detects_problems():
    bad_ltsv = LTSV.replace("surface:が\tpron:>が\tlow_onset:true", "surface:が\tpron:>が\tlow_onset:false")
    bad_ltsv = bad_ltsv.replace("pitch:HL", "pitch:HH")
    mc = ["雨(^Lあ!め)が(が)降る(^Lふる)。{sil-m}", MCORPUS[1]]  # L1
    r = structural_checks(mc, bad_ltsv, {1: "x"})
    assert r["n_l1"] == 1
    assert r["n_register_inconsistent"] == 1
    assert r["n_pitch_mismatch"] == 2  # 1 文目は mcorpus 側が L1 で高低が変わる、2 文目は LTSV 側
    assert r["n_fallback"] == 1


def test_structural_checks_multi_part_tokens():
    ltsv = "surface:東京都\tpron:^とーきょー ^Lと!\tlow_onset:false true\tpitch:HHHH H\nsurface:。\tpron:sil-m\n\n"
    # 1 トークンが 2 部分で 2 句。2 句目は低起の 1 拍目に核（L1）
    r = structural_checks(["東京都(^とーきょー ^Lと!)。{sil-m}"], ltsv, {})
    assert r["n_phrases"] == 2
    assert r["n_l1"] == 1
    assert r["n_register_inconsistent"] == 0
    assert r["n_pitch_mismatch"] == 0


# --- E2b: 基準線と教師の数字、比較実験の語の行（minor 3: 再現できるように関数にする） ---
from keihan_tools.converter import WordInfo  # noqa: E402
from keihan_tools.e2_eval import (converter_word_labels, gold_word_lines, mcorpus_reading,  # noqa: E402
                                  teacher_word_labels)
from keihan_tools.evaluate import word_key  # noqa: E402
from keihan_tools.wiktionary import Pair  # noqa: E402

RULES = {(b, t): "H0" for b in ("1", "2", "3", "4+") for t in ("heiban", "atamadaka", "nakadaka", "odaka")}
RULES[("2", "odaka")] = "L2"
NOUN = WordInfo(1, "和", "名詞")


class Conv:
    def __init__(self):
        self.calls = []

    def predict(self, surface, reading, m, acc, pos, info):
        self.calls.append((surface, reading, m, acc, pos))
        return "H1" if acc == 1 else "L0"


def test_mcorpus_reading_strips_marks():
    assert mcorpus_reading("東京(^とー!きょー)都(^Lと)") == "とーきょーと"
    assert mcorpus_reading("1918(^せ!ん ^きゅ!ーひゃく)") == "せんきゅーひゃく"


def test_converter_word_labels_use_predicted_reading_and_nucleus():
    pairs = [Pair("あめ", 2, 1, "H1", "雨"), Pair("はし", 2, 2, "L2", "橋")]
    conv = Conv()
    got = converter_word_labels(pairs, ["雨(^あ!め)", "橋(^はし)"], conv, info=lambda s: NOUN)
    assert got == {word_key(pairs[0]): "H1", word_key(pairs[1]): "L0"}
    assert conv.calls[1] == ("橋", "はし", 2, 0, "名詞")  # 予測の東京の核（平板）を使い、正解の核は使わない


def test_teacher_word_labels_rule_and_converter_modes():
    pairs = [Pair("はし", 2, 2, "L2", "橋")]
    assert teacher_word_labels(pairs, ["橋(^はし!)"], {}, RULES) == {word_key(pairs[0]): "L2"}
    got = teacher_word_labels(pairs, ["橋(^はし!)"], {}, RULES, converter=Conv(), info=lambda s: NOUN)
    assert got == {word_key(pairs[0]): "L0"}


def test_gold_word_lines_put_gold_label_on_single_token_words():
    pairs = [Pair("さくら", 3, 0, "H2", "桜"), Pair("とーきょーと", 6, 0, "H0", "東京都"),
             Pair("あまえ", 3, 1, "H1", "雨")]
    lines, skipped = gold_word_lines(pairs, ["桜(^さくら)", "東京(^とーきょー)都(と)", "雨(^あめ)"], RULES)
    assert lines == ["桜(^さく!ら)"]
    assert skipped == {"multi_token": 1, "mora_mismatch": 1}


def test_converter_word_labels_predicts_even_without_stage1_output():
    # B0 と同じく、1 段目の出力が無い語にも（拍数 0・核 0 として）ラベルを出す
    pairs = [Pair("あめ", 2, 1, "H1", "雨")]
    got = converter_word_labels(pairs, [""], Conv(), info=lambda s: NOUN)
    assert got == {word_key(pairs[0]): "L0"}


# --- E2c: 変換器のモード（2 段目なし）の実行、新しい予備の文言、C++ と Python の文単位の突き合わせ ---
def test_parse_fallbacks_accepts_converter_fallback_message():
    err = ('W1216 mecari_analyze_main.cc:370] Two-stage: sentence 2 fell back to converter accents: stage 2 failed\n'
           'W1216 mecari_analyze_main.cc:390] Two-stage: 1 of 2 sentences fell back to converter accents\n')
    assert parse_fallbacks(err) == {2: 'stage 2 failed'}


def test_keihan_args_for_each_mode():
    from keihan_tools.e2_eval import keihan_args

    assert keihan_args('m2', None) == ['--keihan_accent_model=m2']
    assert keihan_args('m2', 'two_stage') == ['--keihan_accent_model=m2', '--keihan_mode=two_stage']
    assert keihan_args(None, 'converter') == ['--keihan_mode=converter']
    assert keihan_args(None, 'rules') == ['--keihan_mode=rules']
    import pytest

    with pytest.raises(ValueError):
        keihan_args(None, 'two_stage')
    with pytest.raises(ValueError):
        keihan_args('m2', 'converter')
    with pytest.raises(ValueError):
        keihan_args(None, None)


def test_sentence_parity_counts_and_classifies_differences():
    from keihan_tools.converter import Converter
    from keihan_tools.e2_eval import sentence_parity

    conv = Converter(level='c1', classes=['H0', 'L0'], intercept=[0.0, 0.0], weights={'m=2': [0.0, 1.0]})
    stage1 = ['勉強(^べんきょー)し(し)て(て)', '雨(^あめ)が(が)']
    cpp = ['勉強(^べんきょー)し(し)て(て)', '雨(^Lあめ)が(が)']

    def tagger(text):  # し は動詞、て・が は助詞
        return {'勉強して': [('勉強', '名詞'), ('し', '動詞'), ('て', '助詞')],
                '雨が': [('雨', '名詞'), ('が', '助詞')]}[text]

    r = sentence_parity(stage1, cpp, conv, {'し': False}, frozenset({'し', 'て', 'が'}), tagger)
    assert r['n'] == 2 and r['same_as_python_cpp'] == 2
    assert r['same_as_mecab'] == 2 and r['differences'] == {}
    # 表で し を機能語にすると内容語が 雨 だけになり、MeCab（し は動詞）と結果が分かれる -> 機能語の判定の違い
    conv3 = Converter(level='c1', classes=['H0', 'L0', 'H3'], intercept=[0.0, 0.0, 0.0],
                      weights={'m=2': [0.0, 1.0, 0.0], 'm=3': [0.0, 0.0, 1.0]})

    def tagger3(text):
        return [('雨', '名詞'), ('し', '動詞'), ('て', '助詞')]

    r2 = sentence_parity(['雨(^あめ)し(し)て(て)'], ['雨(^Lあめ)し(し)て(て)'], conv3, {'し': True},
                         frozenset({'て'}), tagger3)
    assert r2['same_as_python_cpp'] == 1 and r2['same_as_mecab'] == 0
    assert r2['differences'] == {'function_word': 1}
    assert r2['examples']['function_word'][0]['mecab'] == '雨(^Lあめ)し(し!)て(て)'
