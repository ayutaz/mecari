# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""E2c: 変換器の C++ の生成（重みと特徴の取り出し）、機能語の表層、Python と同じ動きをする文の付け方。"""
import shutil
import subprocess
from pathlib import Path

import pytest

from keihan_tools.converter import Converter
from keihan_tools.converter_cpp import (
    CPP_LICENSE_LINE,
    cpp_label_sentence,
    cpp_source,
    function_surface_set,
    golden_word_rows,
    write_golden_words,
)

ROOT = Path(__file__).resolve().parents[4]
RULES_DIR = ROOT / "data" / "keihan" / "rules"
GENERATED = ROOT / "mecari" / "keihan" / "tokyo_to_keihan_converter.cc"


def _toy():
    return Converter(level="c3", classes=["H0", "H1", "L0", "L2"], intercept=[0.5, 0.0, 0.25, 0.0],
                     weights={"acc=1": [0.0, 2.0, 0.0, 0.0], "send=る": [0.0, 0.0, 0.0, 1.5],
                              "k0=雨": [0.0, 0.0, 1.0, 0.0], "acc=0": [1e-06, 0.0, 0.0, -0.000125]})


def test_source_has_license_attribution_and_sorted_byte_keys():
    src = cpp_source(_toy(), ["が", "て"])
    assert src.startswith("// " + CPP_LICENSE_LINE + "\n")
    assert "Licensed under the Apache License, Version 2.0" in src
    assert "CC BY-SA 4.0" in src and "data/keihan/LICENSE-DATA.md" in src
    # 埋め込みデータの帰属（Wiktionary・UniDic・Wikipedia）と、バイナリがそれを CC BY-SA で頒布すること
    assert "ja.wiktionary" in src and "UniDic" in src and "BSD-3-Clause" in src
    assert "Wikipedia" in src and "NOTICE" in src
    keys = [ln.split('"')[1] for ln in src.splitlines() if ln.startswith('    {"')]
    assert keys == sorted(keys, key=lambda k: k.encode("utf-8"))
    assert '{"acc=0", {1e-06, 0.0, 0.0, -0.000125}}' in src
    assert "L1" not in [c for c in _toy().classes]
    assert '"が",' in src and '"て",' in src


def test_source_rejects_classes_with_l1():
    bad = Converter(level="c3", classes=["H0", "L1"], intercept=[0.0, 0.0], weights={})
    with pytest.raises(ValueError):
        cpp_source(bad, [])


def test_source_rejects_non_cpp_levels():
    with pytest.raises(ValueError):
        cpp_source(Converter(level=3, classes=["H0"], intercept=[0.0], weights={}), [])


def test_function_surface_set_applies_table_to_closed_list():
    assert function_surface_set({"し": False, "ノ": True}, frozenset({"し", "が"})) == ["が", "ノ"]


def test_cpp_label_sentence_needs_no_mecab_and_has_no_lexicon_or_goshu_exception():
    conv = _toy()
    # 2 字の漢語の例外（語種）は C++ には無い: 2 トークンの 雨 + 戸 は常に前部の式を残す
    out = cpp_label_sentence("雨(^あ!め)戸(ど)が(が)", conv, {}, frozenset({"が"}))
    assert out.startswith("雨(^")
    assert "が(が)" in out


def test_golden_word_rows_cover_train_pairs_and_sentence_calls():
    from keihan_tools.wiktionary import Pair

    conv = _toy()
    rows = golden_word_rows(conv, [Pair("あめ", 2, 1, "H1", "雨")], ["雨(^あ!め)が(が)"], {}, frozenset({"が"}))
    assert ("雨", "あめ", 2, 1, conv.predict("雨", "あめ", 2, 1, "", None)) in rows
    assert len(rows) == len(set(rows))


def test_write_golden_words(tmp_path):
    p = tmp_path / "g.tsv"
    write_golden_words([("雨", "あめ", 2, 1, "H1")], p)
    lines = p.read_text(encoding="utf-8").splitlines()
    assert lines[-1] == "雨\tあめ\t2\t1\tH1"
    assert lines[0].startswith("#")


def test_committed_cpp_is_regenerated_byte_for_byte(tmp_path):
    """mecari/keihan/tokyo_to_keihan_converter.cc は converter_cpp.json と機能語の表から生成したものと同じ。"""
    from keihan_tools.converter_cpp import generate

    out = tmp_path / "tokyo_to_keihan_converter.cc"
    generate(RULES_DIR / "converter_cpp.json", RULES_DIR / "function_surfaces.tsv",
             RULES_DIR / "function_words.txt", out)
    assert out.read_bytes() == GENERATED.read_bytes()


@pytest.mark.skipif(shutil.which("g++") is None, reason="g++ が無い")
def test_generated_cpp_compiles_and_matches_python(tmp_path):
    """生成した C++ を g++ でコンパイルし、Python の predict と同じラベルを返すことを確かめる。"""
    from keihan_tools.converter_cpp import write_cpp

    conv = _toy()
    cc = tmp_path / "conv.cc"
    write_cpp(conv, ["が"], cc)
    main = tmp_path / "main.cc"
    main.write_text(
        '#include <iostream>\n#include <string>\n#include "mecari/keihan/tokyo_to_keihan_converter.h"\n'
        "int main() {\n  std::string s, r; int m, a;\n"
        "  while (std::cin >> s >> r >> m >> a) {\n"
        "    const KeihanLabel l = mecari::ConvertTokyoToKeihanLearned({s, r, m, a});\n"
        "    std::cout << (l.low_onset ? 'L' : 'H') << l.type << ' '\n"
        "              << mecari::IsKeihanFunctionSurface(s) << ' ' << mecari::KeihanMoraCount(r) << '\\n';\n"
        "  }\n}\n", encoding="utf-8")
    exe = tmp_path / "a.out"
    subprocess.run(["g++", "-std=c++20", "-O1", f"-I{ROOT}", str(cc), str(main), "-o", str(exe)], check=True)
    cases = [("雨", "あめ", 2, 1), ("雨", "あめ", 2, 0), ("降る", "ふる", 2, 1), ("食べる", "たべる", 3, 2),
             ("が", "が", 1, 0), ("きゃく", "きゃく", 2, 1), ("ー", "ー", 1, 0)]
    out = subprocess.run([str(exe)], input="".join(f"{s} {r} {m} {a}\n" for s, r, m, a in cases),
                         capture_output=True, text=True, check=True).stdout.split("\n")
    from keihan_tools.wiktionary import morae

    for (s, r, m, a), got in zip(cases, out):
        assert got == f"{conv.predict(s, r, m, a, '', None)} {int(s == 'が')} {morae(r)}", (s, r, m, a)


# --- E2c 修正 1: コミットした正解の TSV が今の Python と同じか（公開モデルは要らない） ---
TESTDATA = ROOT / "mecari" / "keihan" / "testdata"


def _tsv_rows(path):
    with open(path, encoding="utf-8") as f:
        return [ln.rstrip("\n").split("\t") for ln in f if ln.strip() and not ln.startswith("#")]


def test_committed_golden_words_match_current_converter():
    conv = Converter.load(RULES_DIR / "converter_cpp.json")
    rows = _tsv_rows(TESTDATA / "converter_golden_words.tsv")
    assert len(rows) > 3000
    bad = [r for r in rows if conv.predict(r[0], r[1], int(r[2]), int(r[3]), "", None) != r[4]]
    assert bad == []


def test_committed_golden_sentences_match_current_python():
    from keihan_tools.silver import load_function_words, read_function_surfaces

    conv = Converter.load(RULES_DIR / "converter_cpp.json")
    table = read_function_surfaces(RULES_DIR / "function_surfaces.tsv")
    fallback = load_function_words(RULES_DIR / "function_words.txt")
    rows = _tsv_rows(TESTDATA / "converter_golden_sentences.tsv")
    assert len(rows) == 100
    bad = [r[0] for r in rows if cpp_label_sentence(r[1], conv, table, fallback) != r[2]]
    assert bad == []


def test_golden_word_rows_leave_out_silence_units():
    rows = golden_word_rows(_toy(), [], ["836(^はち さ!ん ^ろく!)-(の sil-s)"], {}, frozenset())
    assert rows and all("sil" not in r[1] for r in rows)


# ---------------------------------------------------------------- 京阪式の高低にならない句は H0（M6）
def test_length_in_mora_counts_like_cpp():
    from keihan_tools.converter_cpp import length_in_mora

    # mecari/japanese_moras.h の LengthInMora: かな以外は数えない。単独の小書きかなは 1 拍。
    assert length_in_mora("あめ") == 2
    assert length_in_mora("・") == 0
    assert length_in_mora("aあめ") == 2
    assert length_in_mora("きょー") == 2
    assert length_in_mora("ぃぇー") == 3
    assert length_in_mora("ぃあめ") == 3
    assert length_in_mora("っきゃ") == 2


def test_reset_invalid_phrases_only_touches_phrases_without_a_pattern():
    from keihan_tools.converter_cpp import reset_invalid_phrases

    ok = "雨(^Lあめ!)が(が)、{sil-m}箸(^は!し)を(お)"
    assert reset_invalid_phrases(ok) == ok
    # 核が拍のない部分（かなでない読み）にある: 書き出せないので H0
    assert reset_invalid_phrases("・(^・!)糸(いと)が(が)") == "・(^・)糸(いと)が(が)"
    # 低起で C++ の数え方（LengthInMora）で 1 拍目に核: L1 なので H0。ほかの句はそのまま
    assert (reset_invalid_phrases("雨(^Lあめ!)が(が)ぃ雨(^Lぃあ!め)")
            == "雨(^Lあめ!)が(が)ぃ雨(^ぃあめ)")
    # 句の 2 つ目以降の部分の核は句の頭から数える（L3 は正しい）
    assert reset_invalid_phrases("箸(^Lはし)を(お!)") == "箸(^Lはし)を(お!)"


def test_cpp_label_sentence_gives_h0_where_cpp_does():
    # C++ の ConvertAccentsToKeihanTest.EveryPhraseHasAPitchPattern と同じ入力: 変換器が拍のない「・」に核を置く
    conv = Converter.load(RULES_DIR / "converter_cpp.json")
    for line, want in [("・(^・)糸(いと!)", "・(^・)糸(いと)"), ("a(^a)糸(いと!)", "a(^a)糸(いと)"),
                       ("・・(^・・)心(こころ!)", "・・(^・・)心(こころ)")]:
        assert cpp_label_sentence(line, conv, {}, frozenset({"が"})) == want, line
