# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
import bz2
import shutil
import subprocess

import pytest

from keihan_tools.rules import (
    BUCKETS,
    TYPES,
    Pair,
    cross_validate,
    evaluate,
    fit_from_split,
    fit_majority_rules,
    mora_bucket,
    tokyo_type,
    write_cpp_table,
    write_rules_tsv,
)
from keihan_tools.wiktionary import extract_pairs, extract_pairs_from_page


def P(reading, m, acc, label):
    return Pair(reading, m, acc, label)


def test_tokyo_type_and_bucket():
    assert tokyo_type(3, 0) == "heiban"
    assert tokyo_type(3, 1) == "atamadaka"
    assert tokyo_type(3, 3) == "odaka"
    assert tokyo_type(4, 2) == "nakadaka"
    assert tokyo_type(1, 1) == "atamadaka"
    assert tokyo_type(2, 3) is None  # 核が拍数を超える
    assert [mora_bucket(m) for m in (1, 2, 3, 4, 7)] == ["1", "2", "3", "4+", "4+"]


def test_majority_rule_small():
    pairs = [
        P("あめ", 2, 1, "H1"), P("いし", 2, 1, "H1"), P("うみ", 2, 1, "L2"),
        P("かぜ", 2, 0, "H0"),
    ]
    r = fit_majority_rules(pairs, fill=False)
    assert r[("2", "atamadaka")] == "H1"
    assert r[("2", "heiban")] == "H0"
    assert ("3", "heiban") not in r


def test_tie_is_deterministic():
    pairs = [P("a", 3, 0, "L0"), P("b", 3, 0, "H0")]
    assert fit_majority_rules(pairs, fill=False)[("3", "heiban")] == "H0"
    assert fit_majority_rules(pairs[::-1], fill=False)[("3", "heiban")] == "H0"


def test_fallback_to_bucket_majority_then_h0():
    pairs = [P("a", 2, 1, "H1"), P("b", 2, 1, "H1"), P("c", 2, 0, "H0")]
    r = fit_majority_rules(pairs)
    assert len(r) == len(BUCKETS) * len(TYPES)
    assert r[("2", "nakadaka")] == "H1"  # 2 拍の拍数だけの多数派
    assert r[("2", "odaka")] == "H1"
    assert r[("4+", "heiban")] == "H0"  # 4+ のデータなし -> H0


def test_heldout_never_influences_rules():
    train = [P("あめ", 2, 1, "H1"), P("いし", 2, 1, "H1")]
    held_a = [P("うみ", 2, 1, "L2")] * 50
    held_b = [P("うみ", 2, 1, "L0")] * 7
    split = {"あめ": "train", "いし": "train", "うみ": "heldout"}
    r1 = fit_from_split(train + held_a, split)
    r2 = fit_from_split(train + held_b, split)
    assert r1 == r2 == fit_majority_rules(train)
    assert r1[("2", "atamadaka")] == "H1"


def test_fit_from_split_rejects_unknown_reading():
    with pytest.raises(KeyError):
        fit_from_split([P("x", 2, 1, "H1")], {})


def test_cross_validate_known_values():
    pairs = [P("r%d" % i, 2, 1, "H1") for i in range(10)]
    cv = cross_validate(pairs, k=5, seed=0)
    assert cv["label"] == cv["register"] == cv["nucleus"] == 1.0
    assert cv["n"] == 10
    pairs = [P("r%d" % i, 2, 1, "H1" if i % 2 == 0 else "H2") for i in range(10)]
    ev = evaluate({("2", "atamadaka"): "H1"}, pairs)
    assert ev["label"] == 0.5 and ev["register"] == 1.0 and ev["nucleus"] == 0.5 and ev["n"] == 10
    assert ev["copy_tokyo_nucleus"] == 0.5


def test_cv_folds_are_by_reading():
    pairs = []
    for i in range(10):
        pairs += [P("r%d" % i, 2, 1, "H1"), P("r%d" % i, 2, 1, "H1")]
    assert cross_validate(pairs, k=5, seed=1)["n"] == 20


def test_no_l1_in_table(tmp_path):
    pairs = [P("a", 2, 1, "L1"), P("b", 2, 1, "L1"), P("c", 2, 1, "H1")]
    r = fit_majority_rules(pairs)
    assert "L1" not in r.values()
    assert r[("2", "atamadaka")] == "H1"
    p = tmp_path / "t.tsv"
    write_rules_tsv(r, str(p))
    assert "L1" not in p.read_text(encoding="utf-8").split()


def test_write_cpp_table(tmp_path):
    pairs = [P("a", 2, 1, "H1"), P("b", 3, 0, "L0"), P("c", 4, 0, "H0"), P("d", 4, 2, "L3")]
    r = fit_majority_rules(pairs)
    p = tmp_path / "tokyo_to_keihan_rules.cc"
    write_cpp_table(r, str(p))
    src = p.read_text(encoding="utf-8")
    assert "KeihanLabel ConvertTokyoToKeihan(int mora_count, int tokyo_type)" in src
    assert "struct KeihanLabel" in src  # ヘッダー仕様のコメント
    assert "{true, 1}" not in src  # L1 は表に出ない
    assert src.startswith("// Copyright 2026 The Mecari Keihan fork contributors.\n")  # フォークの著作権表記
    assert "Licensed under the Apache License, Version 2.0" in src
    # 埋め込みの表は Wiktionary 由来（CC BY-SA 4.0）。帰属と、バイナリが表を CC BY-SA で頒布することを書く
    assert "CC BY-SA 4.0" in src and "ja.wiktionary" in src
    assert "data/keihan/LICENSE-DATA.md" in src and "NOTICE" in src
    gxx = shutil.which("g++")
    if gxx:
        (tmp_path / "tokyo_to_keihan_rules.h").write_text(
            "#pragma once\nstruct KeihanLabel { bool low_onset; int type; };\n"
            "KeihanLabel ConvertTokyoToKeihan(int mora_count, int tokyo_type);\n")
        (tmp_path / "main.cc").write_text(
            '#include "tokyo_to_keihan_rules.h"\n#include <cstdio>\n'
            "int main(){ KeihanLabel a=ConvertTokyoToKeihan(3,0), b=ConvertTokyoToKeihan(2,1),"
            " c=ConvertTokyoToKeihan(9,2), d=ConvertTokyoToKeihan(1,3), e=ConvertTokyoToKeihan(5,9);\n"
            ' std::printf("%d%d %d%d %d%d %d%d %d%d", a.low_onset, a.type, b.low_onset, b.type,'
            " c.low_onset, c.type, d.low_onset, d.type, e.low_onset, e.type); }\n")
        exe = tmp_path / "a.out"
        subprocess.run([gxx, "-std=c++17", "-Wall", "-Werror", "-I", str(tmp_path),
                        str(p), str(tmp_path / "main.cc"), "-o", str(exe)], check=True)
        out = subprocess.run([str(exe)], capture_output=True, text=True, check=True).stdout
        # (3,heiban)=L0, (2,atamadaka)=H1, (9 拍,nakadaka)=L3, 1 拍の odaka は
        # データなし -> H0, 範囲外の型は H0
        assert out == "10 01 13 00 00"


def test_extract_pairs_from_page_text():
    text = (
        "{{ja-pron|ほご|acc=1}}\n===名詞===\n{{ja-accent-common|region=京阪|a|ほ|ご}}\n"
        "{{ja-pron|いろ|acc=1|acc2=2|acc2_loc=somewhere}}\n"
    )
    ps = extract_pairs_from_page(text, "保護")
    assert [(p.reading, p.morae, p.tokyo_acc, p.label) for p in ps] == [("ほご", 2, 1, "H1")]


def test_pairs_skip_ambiguous_tokyo():
    text = "{{ja-pron|はし|acc=1|acc2=2}}\n{{ja-accent-common|region=京阪|a|は|し}}\n"
    assert extract_pairs_from_page(text, "橋") == []


def test_pairs_ignore_edit_summary(tmp_path):
    xml = (
        '<mediawiki xmlns="x"><page><title>保護</title><ns>0</ns><revision>'
        "<comment>{{ja-pron|ほご|acc=3}} {{ja-accent-common|region=京阪|a|ほ|ご}}</comment>"
        "<text>{{ja-pron|ほご|acc=1}}\n{{ja-accent-common|region=京阪|a|ほ|ご}}</text>"
        "</revision></page></mediawiki>"
    )
    d = tmp_path / "d.xml.bz2"
    d.write_bytes(bz2.compress(xml.encode()))
    ps = extract_pairs(str(d))
    assert [(p.reading, p.tokyo_acc) for p in ps] == [("ほご", 1)]


def test_duplicate_entries_on_same_page_counted_once():
    text = (
        "{{ja-pron|はし|acc=1}}\n===名詞===\n{{ja-accent-common|region=京阪|a|は|し}}\n"
        "===動詞===\n{{ja-accent-common|region=京阪|a|は|し}}\n"
        "{{ja-accent-common|region=京阪|h||はし}}\n"
    )
    ps = extract_pairs_from_page(text, "橋")
    assert [(p.reading, p.label) for p in ps] == [("はし", "H1"), ("はし", "H0")]


def test_generated_cpp_tables_are_identical_and_up_to_date(tmp_path):
    """data 側の生成物と mecari/keihan/ の複製がバイト単位で同じで、規則の TSV から作り直しても同じ。"""
    from pathlib import Path

    from keihan_tools.rules import read_rules_tsv

    root = Path(__file__).resolve().parents[4]
    data = root / "data" / "keihan" / "rules" / "tokyo_to_keihan_rules.cc"
    copy = root / "mecari" / "keihan" / "tokyo_to_keihan_rules.cc"
    assert data.read_bytes() == copy.read_bytes()
    regen = tmp_path / "tokyo_to_keihan_rules.cc"
    write_cpp_table(read_rules_tsv(str(root / "data" / "keihan" / "rules" / "tokyo_to_keihan.tsv")), str(regen))
    assert regen.read_bytes() == data.read_bytes()
