# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""LTSV の読み取り（バイナリもモデルも要らない）。"""
from mecari_keihan import parse_ltsv

# `mecari_analyze_main --keihan --output_format=ltsv` の実際の出力の形
# （2 文。無音のトークンには low_onset・pitch が無い。部分が 3 つのトークンもある）。
OUTPUT = (
    "surface:雨\tpron:^あ!め\tlow_onset:false\tpitch:HL\n"
    "surface:が\tpron:>が\tlow_onset:false\tpitch:L\n"
    "surface:降る\tpron:^Lふる!\tlow_onset:true\tpitch:LH\n"
    "surface:。\tpron:sil-m\n"
    "\n"
    "surface:タワー\tpron:>た!わー\thas_preceding_space:true\tlow_onset:false\tpitch:HLL\n"
    "surface:ABC\tpron:^えー >びー >し!ー\tlow_onset:false false false\tpitch:HH HH HL\n"
    "\n"
)


def test_tokens_are_dicts_of_the_ltsv_fields():
    tokens = parse_ltsv(OUTPUT)
    assert [t["surface"] for t in tokens] == ["雨", "が", "降る", "。", "タワー", "ABC"]
    assert tokens[0] == {"sentence": 0, "surface": "雨", "pron": "^あ!め",
                         "low_onset": "false", "pitch": "HL"}
    assert tokens[2]["low_onset"] == "true" and tokens[2]["pitch"] == "LH"
    assert tokens[4]["has_preceding_space"] == "true"
    # 部分ごとの値は LTSV と同じく空白区切りのまま
    assert tokens[5]["pron"] == "^えー >びー >し!ー"
    assert tokens[5]["pitch"] == "HH HH HL"


def test_sentence_index_follows_blank_lines():
    assert [t["sentence"] for t in parse_ltsv(OUTPUT)] == [0, 0, 0, 0, 1, 1]


def test_empty_sentences_advance_the_sentence_index():
    # トークンが 0 個の文は、空行 1 つだけとして出力される（WriteSentence）。その文も数える。
    a = "surface:雨\tpron:^あ!め\tlow_onset:false\tpitch:HL\n"
    b = "surface:が\tpron:>が\tlow_onset:false\tpitch:L\n"
    assert [t["sentence"] for t in parse_ltsv(a + "\n" + "\n" + b + "\n")] == [0, 2]
    assert [t["sentence"] for t in parse_ltsv("\n" + "\n" + a + "\n")] == [2]
    assert [t["sentence"] for t in parse_ltsv(a + "\n" + "\n" + "\n" + b + "\n")] == [0, 3]
    assert [t["sentence"] for t in parse_ltsv("\r\n" + a + "\r\n")] == [1]  # CRLF でも同じ
    assert [t["sentence"] for t in parse_ltsv(a + "\n" + b)] == [0, 1]  # 最後の空行が無い出力


def test_tokens_without_accent_get_empty_keihan_fields():
    silence = parse_ltsv(OUTPUT)[3]
    assert silence["pron"] == "sil-m"
    assert silence["low_onset"] == "" and silence["pitch"] == ""


def test_value_may_contain_a_colon():
    (token,) = parse_ltsv("surface::\tpron:sil-s\n\n")
    assert token["surface"] == ":"


def test_empty_output_and_crlf():
    assert parse_ltsv("") == []
    assert parse_ltsv("\n\n") == []
    tokens = parse_ltsv("surface:雨\tpron:^あ!め\tlow_onset:false\tpitch:HL\r\n\r\n")
    assert tokens == [{"sentence": 0, "surface": "雨", "pron": "^あ!め", "low_onset": "false",
                       "pitch": "HL"}]


def test_lines_split_only_on_newlines():
    # 値の中の \x0c・U+2028 などで行を切らない。
    (token,) = parse_ltsv("surface:a\x0cb c\tpron:sil-s\r\n\r\n")
    assert token["surface"] == "a\x0cb c"


def test_output_without_trailing_blank_line():
    tokens = parse_ltsv("surface:雨\tpron:^あ!め\tlow_onset:false\tpitch:HL")
    assert len(tokens) == 1 and tokens[0]["sentence"] == 0


def test_malformed_field_is_an_error():
    import pytest

    with pytest.raises(ValueError, match="line 1"):
        parse_ltsv("surface:雨\tno-colon\n")
