# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""data/keihan/rules/function_words.txt を UniDic の辞書（LTSV）から作り直す CLI（M9）。"""
import os
from pathlib import Path

import pytest

from keihan_tools import function_words

ROOT = Path(__file__).resolve().parents[4]
COMMITTED = ROOT / "data/keihan/rules/function_words.txt"
# 本物の入力: 本家の import_unidic_main で UniDic cwj 3.1.1 から作った dic.ltsv（リポジトリの外）
REAL_DIC = Path(os.environ.get("KEIHAN_UNIDIC_DIC", "/root/mecari-build/work/res/dic.ltsv"))


def test_header_matches_the_committed_file():
    assert COMMITTED.read_text(encoding="utf-8").splitlines()[0] == function_words.HEADER


def test_cli_writes_header_and_sorted_hiragana_function_words(tmp_path):
    dic = tmp_path / "dic.ltsv"
    dic.write_text("\n".join([
        "surface:の\tpron:の\tpos:助詞,格助詞",
        "surface:が\tpron:が\tpos:助詞,格助詞",
        "surface:が\tpron:が\tpos:接続詞",  # 同じ表層は 1 回
        "surface:ない\tpron:ない\tpos:助動詞",
        "surface:ナイ\tpron:ない\tpos:助動詞",  # 片仮名は除く
        "surface:本\tpron:ほん\tpos:名詞,普通名詞",
        "surface:ほん\tpron:ほん\tpos:名詞,普通名詞",  # 助詞・助動詞でない
    ]) + "\n", encoding="utf-8")
    out = tmp_path / "fw.txt"
    function_words.main(["--dic", str(dic), "--out", str(out)])
    assert out.read_text(encoding="utf-8") == function_words.HEADER + "\nが\nない\nの\n"


@pytest.mark.skipif(not REAL_DIC.is_file(), reason=f"UniDic の dic.ltsv が無い（{REAL_DIC}。KEIHAN_UNIDIC_DIC で指定）")
def test_cli_reproduces_the_committed_file_from_unidic(tmp_path):
    out = tmp_path / "fw.txt"
    function_words.main(["--dic", str(REAL_DIC), "--out", str(out)])
    assert out.read_bytes() == COMMITTED.read_bytes()
