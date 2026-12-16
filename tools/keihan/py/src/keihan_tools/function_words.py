# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""閉じた機能語のリスト `data/keihan/rules/function_words.txt` を UniDic の辞書（LTSV）から作り直す。

  uv run python -m keihan_tools.function_words --dic <dic.ltsv> [--out <function_words.txt>]

<dic.ltsv> は本家の `import_unidic_main` で UniDic cwj 3.1.1 から作った辞書（リポジトリの外）。
中身の選び方は `keihan_tools.silver.build_function_words`（助詞か助動詞の項目を 1 つでも持つ平仮名だけの表層）。
出力は 1 行目の説明（HEADER）と、表層を 1 行に 1 つ（Python の文字列順）。コミットしたファイルとバイト単位で同じになる
（テスト: tests/test_function_words_cli.py）。C++ の変換器（mecari/keihan/tokyo_to_keihan_converter.cc）に埋め込む
ときは、続けて `python -m keihan_tools.converter_cpp generate` を実行する。
"""
from __future__ import annotations

import argparse
from pathlib import Path

from keihan_tools.silver import FUNCTION_WORDS_TXT, build_function_words

HEADER = (
    "# 閉じた機能語のリスト（keihan_tools.silver.build_function_words）。UniDic cwj 3.1.1（BSD-3-Clause を選択）の辞書で、"
    "助詞か助動詞の項目を 1 つでも持つ平仮名だけの表層。文脈の中の MeCab の境界がトークンと合わないときの予備"
)


def render(words: list[str]) -> str:
    return "\n".join([HEADER, *words]) + "\n"


def main(argv: list[str] | None = None) -> None:
    ap = argparse.ArgumentParser(description="function_words.txt を UniDic の辞書（LTSV）から作り直す")
    ap.add_argument("--dic", required=True, help="import_unidic_main で作った UniDic の dic.ltsv")
    ap.add_argument("--out", default=str(FUNCTION_WORDS_TXT), help="出力（既定: data/keihan/rules/function_words.txt）")
    a = ap.parse_args(argv)
    words = build_function_words(a.dic)
    Path(a.out).write_text(render(words), encoding="utf-8")
    print(f"{a.out}: {len(words)} words")


if __name__ == "__main__":
    main()
