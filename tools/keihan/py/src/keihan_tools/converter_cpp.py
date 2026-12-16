# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""E2c: 東京式 -> 京阪式の変換器（C++ に移せる特徴 c1 / c2 / c3）を C++ にする。

- `generate`: 重み（data/keihan/rules/converter_cpp.json）と機能語の表層から mecari/keihan/tokyo_to_keihan_converter.cc
  を作る（重み・特徴の取り出し・機能語の表層の一覧）。B2 の規則表と同じく生成物は手で編集しない。
- `cpp_label_sentence`: C++ の変換器のモード（mecari/keihan/two_stage_analyzer.cc の
  `ConvertAccentsTokyoToKeihanLearned`）と同じ手順で 1 文に京阪式を付ける Python 版。`silver.label_sentence` の変換器の
  モードに、辞書なし・語種なし（漢語 2 字の例外なし）・機能語は表層だけで決める（`silver.surface_function_mask`）を渡したもの。
- `golden_*`: Python と C++ の突き合わせに使う正解の TSV（mecari/keihan/testdata/）。

CLI（tools/keihan/py で `uv run python -m keihan_tools.converter_cpp ...`）:
  function-table  1 段目の出力（jsonl の mcorpus）を文脈の中の MeCab で判定し、data/keihan/rules/function_surfaces.tsv を作る
  generate        mecari/keihan/tokyo_to_keihan_converter.cc を作る
  golden          Wiktionary の train 側の語と評価文 100 件のトークンで、正解の TSV を作る（公開モデルが要る）
"""
from __future__ import annotations

import json
import os
from pathlib import Path
from typing import Iterable, Sequence

from .converter import CPP_LEVELS, Converter, WordInfo, valid_label
from .evaluate import DEFAULT_DATA_DIR

ROOT = Path(__file__).resolve().parents[5]
CPP_OUT = ROOT / "mecari" / "keihan" / "tokyo_to_keihan_converter.cc"
TESTDATA = ROOT / "mecari" / "keihan" / "testdata"
CPP_LICENSE_LINE = "Copyright 2026 The Mecari Keihan fork contributors."

_LICENSE = f"""\
// {CPP_LICENSE_LINE}
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
"""

_NOTICE = """\
// 自動生成: keihan_tools.converter_cpp（手で編集しない）。作り直しは
//   cd tools/keihan/py && uv run python -m keihan_tools.converter_cpp generate
//
// 東京式の核 -> 京阪式ラベル（上野式）の変換器（多項ロジスティック回帰、特徴 {level}、C={C}）。
// 重み（kIntercept と kWeights）は data/keihan/rules/converter_cpp.json と同じ値で、Wiktionary 日本語版の記事から
// 抽出した京阪アクセント（train 側 {n_train}）だけで学習した派生物。重みは CC BY-SA 4.0
// （帰属: ja.wiktionary の編集者。data/keihan/LICENSE-DATA.md を参照）。
// 機能語の表層（kFunctionSurfaces）は data/keihan/rules/function_words.txt（UniDic から機械的に抽出）に
// data/keihan/rules/function_surfaces.tsv の判定を当てた一覧。
//
// ライセンスの区分:
// - このファイルのコード（特徴の取り出し、点の計算、関数）は上の Apache License 2.0。
// - 埋め込みデータのうち重み（kIntercept、kWeights）は、ja.wiktionary の編集者（ja.wiktionary contributors）の
//   著作物から派生したデータで、CC BY-SA 4.0（https://creativecommons.org/licenses/by-sa/4.0/）で提供する。
// - 機能語の表層の一覧（kFunctionSurfaces）は UniDic（unidic-cwj-3.1.1。BSD-3-Clause を選択。
//   Copyright (c) 2011-2021, The UniDic Consortium ほか）から抽出した一覧に、Wikipedia 日本語版の文で数えた
//   回数（文の本文は含まない）で決めた上書きを当てたもの。保守的に CC BY-SA 4.0（帰属: Wikipedia 日本語版の
//   執筆者）としても扱う。UniDic の BSD-3-Clause の全文は data/keihan/LICENSE-DATA.md。
// - このファイルを含むバイナリ（mecari_analyze_main、ウェブデモの WASM など）は、上の埋め込みデータを
//   CC BY-SA 4.0 の条件で頒布することになる（リポジトリ直下の NOTICE を参照）。
//
// 特徴の取り出しと点の計算は keihan_tools.converter（cpp_features、Converter.predict）と同じ順に行うので、
// Python と同じラベルになる（mecari/keihan/tokyo_to_keihan_converter_test で確かめる）。
"""

_PRELUDE = """\
#include "mecari/keihan/tokyo_to_keihan_converter.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <numeric>
#include <string>
#include <string_view>
#include <vector>

namespace mecari {
namespace {

"""

_EXTRACTOR = r"""
// ---------------------------------------------------------------- 特徴の取り出し
// keihan_tools.converter.cpp_features と同じ特徴を同じ順に作る。

struct Char {
  char32_t code;
  std::string_view text;
};

// UTF-8 の文字列を 1 字ずつに分ける（入力は正しい UTF-8 とする）。
std::vector<Char> Chars(std::string_view s) {
  std::vector<Char> out;
  size_t i = 0;
  while (i < s.size()) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    size_t n = 1;
    char32_t code = c;
    if (c >= 0xF0) {
      n = 4;
      code = c & 0x07;
    } else if (c >= 0xE0) {
      n = 3;
      code = c & 0x0F;
    } else if (c >= 0xC0) {
      n = 2;
      code = c & 0x1F;
    }
    if (i + n > s.size()) n = s.size() - i;
    for (size_t j = 1; j < n; ++j) {
      code = (code << 6) | (static_cast<unsigned char>(s[i + j]) & 0x3F);
    }
    out.push_back({code, s.substr(i, n)});
    i += n;
  }
  return out;
}

// keihan_tools.wiktionary.SMALL
bool IsSmallKana(char32_t c) {
  switch (c) {
    case 0x3083: case 0x3085: case 0x3087:  // ゃゅょ
    case 0x3041: case 0x3043: case 0x3045: case 0x3047: case 0x3049:  // ぁぃぅぇぉ
    case 0x308E:  // ゎ
    case 0x30E3: case 0x30E5: case 0x30E7:  // ャュョ
    case 0x30A1: case 0x30A3: case 0x30A5: case 0x30A7: case 0x30A9:  // ァィゥェォ
    case 0x30EE:  // ヮ
      return true;
    default:
      return false;
  }
}

// Python の str.isspace と同じ文字。
bool IsSpace(char32_t c) {
  return (c >= 0x09 && c <= 0x0D) || (c >= 0x1C && c <= 0x20) || c == 0x85 ||
         c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) ||
         c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F ||
         c == 0x3000;
}

// keihan_tools.converter._script
char Script(char32_t c) {
  if ((c >= 0x4E00 && c <= 0x9FFF) || c == 0x3005) return 'K';
  if (c >= 0x3041 && c <= 0x309F) return 'h';
  if (c >= 0x30A1 && c <= 0x30FF) return 'k';
  return 'o';
}

// keihan_tools.converter.moras: 小書きのかなは前の拍に付ける。
std::vector<std::string> Moras(std::string_view reading) {
  std::vector<std::string> out;
  for (const Char& c : Chars(reading)) {
    if (IsSmallKana(c.code) && !out.empty()) {
      out.back() += c.text;
    } else {
      out.emplace_back(c.text);
    }
  }
  return out;
}

bool IsSpecialMora(std::string_view mora) {
  return mora == "ー" || mora == "ん" || mora == "っ" || mora == "い" ||
         mora == "う";
}

// keihan_tools.rules.tokyo_type（拍数 0 と範囲外は "bad"）
std::string TokyoType(int m, int acc) {
  if (m == 0) return "bad";
  if (acc == 0) return "heiban";
  if (acc == 1) return "atamadaka";
  if (acc == m) return "odaka";
  if (1 < acc && acc < m) return "nakadaka";
  return "bad";
}

// keihan_tools.rules.mora_bucket
std::string MoraBucket(int m) {
  if (m >= 4) return "4+";
  return std::to_string(std::max(m, 1));
}

std::string PyBool(bool b) { return b ? "True" : "False"; }

std::vector<std::string> Features(const ConverterInput& input) {
  const int m = input.mora_count;
  const int acc = input.tokyo_nucleus;
  const std::string t = TokyoType(m, acc);
  const std::string bt = MoraBucket(m) + "|" + t;
  const std::vector<std::string> ms = Moras(input.reading);
  const std::vector<Char> surface = Chars(input.surface);
  const std::string first = ms.empty() ? "" : ms.front();
  const std::string last = ms.empty() ? "" : ms.back();
  std::string scr;
  for (const Char& c : surface) {
    const char s = Script(c.code);
    if (scr.find(s) == std::string::npos) scr += s;
  }
  std::sort(scr.begin(), scr.end());
  std::string spnuc = "na";
  if (acc != 0) {
    spnuc = PyBool(0 < acc && acc < static_cast<int>(ms.size()) &&
                   IsSpecialMora(ms[acc]));
  }

  std::vector<std::string> f = {
      "bt=" + bt,
      "m=" + std::to_string(std::min(m, 6)),
      "acc=" + std::to_string(std::min(acc, 6)),
      "mt=" + std::to_string(std::min(m, 6)) + "|" + t,
      "fromend=" + std::to_string(acc != 0 ? m - acc : -1),
      "first=" + first,
      "last=" + last,
      "sp2=" + PyBool(ms.size() > 1 && IsSpecialMora(ms[1])),
      "spnuc=" + spnuc,
      "scr=" + scr,
  };
  if (kLevel >= 2) {
    std::vector<std::string_view> kanji;
    for (const Char& c : surface) {
      if (Script(c.code) == 'K') kanji.push_back(c.text);
    }
    if (!kanji.empty()) {
      f.push_back("k0=" + std::string(kanji.front()));
      f.push_back("kl=" + std::string(kanji.back()));
      f.push_back("k0_bt=" + std::string(kanji.front()) + "|" + bt);
    }
    f.push_back("first_bt=" + first + "|" + bt);
  }
  if (kLevel >= 3) {
    std::string send;
    if (!surface.empty()) {
      const Char& c = surface.back();
      const char s = Script(c.code);
      send = s == 'h' ? std::string(c.text) : std::string(1, s);
    }
    f.push_back("send=" + send);
    f.push_back("send_bt=" + send + "|" + bt);
  }
  return f;
}

const Weights* FindWeights(std::string_view key) {
  const auto it = std::lower_bound(
      std::begin(kWeights), std::end(kWeights), key,
      [](const Weights& w, std::string_view k) { return w.key < k; });
  if (it == std::end(kWeights) || it->key != key) return nullptr;
  return it;
}

// keihan_tools.converter.valid_label
bool ValidLabel(const KeihanLabel& label, int m) {
  return label.type <= std::max(m, 0) && !(label.low_onset && label.type == 1);
}

}  // namespace

KeihanLabel ConvertTokyoToKeihanLearned(const ConverterInput& input) {
  double scores[kNumClasses];
  std::copy(std::begin(kIntercept), std::end(kIntercept), scores);
  for (const std::string& feature : Features(input)) {
    if (const Weights* w = FindWeights(feature)) {
      for (int i = 0; i < kNumClasses; ++i) scores[i] += w->w[i];
    }
  }
  int order[kNumClasses];
  std::iota(std::begin(order), std::end(order), 0);
  std::stable_sort(std::begin(order), std::end(order),
                   [&](int a, int b) { return scores[a] > scores[b]; });
  for (const int i : order) {
    if (ValidLabel(kClasses[i], input.mora_count)) return kClasses[i];
  }
  return {false, 0};
}

bool IsKeihanFunctionSurface(std::string_view surface) {
  return std::binary_search(std::begin(kFunctionSurfaces),
                            std::end(kFunctionSurfaces), surface);
}

int KeihanMoraCount(std::string_view reading) {
  int n = 0;
  for (const Char& c : Chars(reading)) {
    if (!IsSmallKana(c.code) && !IsSpace(c.code)) ++n;
  }
  return n;
}

}  // namespace mecari
"""


def _c_string(s: str) -> str:
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def _num(x: float) -> str:
    return repr(float(x))


def _bytes_key(s: str) -> bytes:
    return s.encode("utf-8")


def cpp_source(conv: Converter, function_surfaces: Sequence[str], meta: dict | None = None) -> str:
    """変換器（C++ に移せる特徴のもの）と機能語の表層の一覧から C++ のソースを作る。"""
    if conv.level not in CPP_LEVELS:
        raise ValueError(f"C++ に移せない特徴の変換器: level={conv.level}")
    labels = []
    for c in conv.classes:
        if not valid_label(c, 99):
            raise ValueError(f"上野式として正しくないクラス: {c}")
        labels.append("{%s, %d}" % ("true" if c[0] == "L" else "false", int(c[1:])))
    meta = meta or {}
    n = len(conv.classes)
    out = [_LICENSE, "\n", _NOTICE.format(level=conv.level, C=meta.get("C", "?"),
                                         n_train=meta.get("n_train", "?")), "\n", _PRELUDE]
    out.append(f"// 特徴の種類: c1 = 1, c2 = 2, c3 = 3（keihan_tools.converter.CPP_LEVELS）\n")
    out.append(f"constexpr int kLevel = {CPP_LEVELS.index(conv.level) + 1};\n")
    out.append(f"constexpr int kNumClasses = {n};\n\n")
    out.append("// クラス（" + ", ".join(conv.classes) + "）\n")
    out.append("constexpr KeihanLabel kClasses[kNumClasses] = {\n")
    out.extend(f"    {lab},\n" for lab in labels)
    out.append("};\n\n")
    out.append("constexpr double kIntercept[kNumClasses] = {\n")
    out.append("    " + ", ".join(_num(x) for x in conv.intercept) + ",\n};\n\n")
    out.append("struct Weights {\n  std::string_view key;\n  double w[kNumClasses];\n};\n\n")
    out.append("// 特徴（キー=値）ごとの重み。キーのバイト列の順に並べてある（二分探索）。\n")
    out.append("constexpr Weights kWeights[] = {\n")
    for k in sorted(conv.weights, key=_bytes_key):
        w = conv.weights[k]
        if len(w) != n:
            raise ValueError(f"重みの数がクラスの数と違う: {k}")
        out.append(f"    {{{_c_string(k)}, {{{', '.join(_num(x) for x in w)}}}}},\n")
    out.append("};\n\n")
    out.append("// 句の 2 つ目以降のトークンで機能語（助詞・助動詞）とみなす表層。バイト列の順。\n")
    out.append("constexpr std::string_view kFunctionSurfaces[] = {\n")
    out.extend(f"    {_c_string(s)},\n" for s in sorted(set(function_surfaces), key=_bytes_key))
    out.append("};\n")
    out.append(_EXTRACTOR)
    return "".join(out)


def write_cpp(conv: Converter, function_surfaces: Sequence[str], path: str | Path, meta: dict | None = None) -> None:
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(cpp_source(conv, function_surfaces, meta))


def function_surface_set(table: dict[str, bool], fallback: Iterable[str]) -> list[str]:
    """閉じたリストに表の判定を当てた、機能語とみなす表層の一覧（バイト列の順）。"""
    out = {s for s in fallback if table.get(s, True)} | {s for s, f in table.items() if f}
    return sorted(out, key=_bytes_key)


def generate(converter_json: str | Path, function_surfaces_tsv: str | Path, function_words_txt: str | Path,
             out: str | Path = CPP_OUT) -> None:
    from .silver import load_function_words, read_function_surfaces

    import re

    conv = Converter.load(converter_json)
    meta = json.loads(Path(converter_json).read_text(encoding="utf-8")).get("meta", {})
    mt = re.search(r"(\d+) 対", meta.get("trained_on", ""))
    n = mt.group(1) if mt else "?"
    surfaces = function_surface_set(read_function_surfaces(str(function_surfaces_tsv)),
                                    load_function_words(str(function_words_txt)))
    write_cpp(conv, surfaces, out, {"C": meta.get("C", "?"), "n_train": f"{n} 対"})


# ---------------------------------------------------------------- C++ と同じ文の付け方
def _no_info(surface: str) -> WordInfo:
    return WordInfo(0, "none", "")


def cpp_label_sentence(line: str, conv, table: dict[str, bool], fallback: frozenset[str]) -> str:
    """C++ の変換器のモードと同じ手順の京阪式の付け方（辞書なし・語種なし・機能語は表層だけ）。

    C++ の `ConvertAccentsToKeihan` と同じく、最後に京阪式の高低にならない句を H0 にする（`reset_invalid_phrases`）。"""
    from .silver import label_sentence, surface_function_mask

    return reset_invalid_phrases(label_sentence(line, {}, {}, None, conv, info=_no_info,
                                                function_mask=surface_function_mask(table, fallback)))


_YOON = frozenset("ぁぃぅぇぉゎゃゅょァィゥェォヮャュョ")
_NO_YOON_AFTER = _YOON | frozenset("ーッンっん")


def _is_kana(c: str) -> bool:
    return "ぁ" <= c <= "ゖ" or "ァ" <= c <= "ヺ" or c == "ー"


def length_in_mora(pron: str) -> int:
    """C++ の `LengthInMora`（mecari/japanese_moras.h）と同じ拍の数え方。かな以外は数えず、拗音の小書きかなは前のかなと
    1 拍。単独の小書きかな（ぃぇー の ぃ など）は 1 拍。変換器の数え方（`wiktionary.morae`）とはここが違う。"""
    n = i = 0
    while i < len(pron):
        c = pron[i]
        i += 1
        if _is_kana(c):
            n += 1
            if c not in _NO_YOON_AFTER and i < len(pron) and pron[i] in _YOON:
                i += 1
    return n


def _unit_body(unit: str) -> str:
    if unit.startswith("^L"):
        return unit[2:]
    return unit[1:] if unit.startswith("^") else unit


def reset_invalid_phrases(line: str) -> str:
    """京阪式の mcorpus 1 文で、C++ の `KeihanPhrasePitches` と書き出しが受け付けない句を H0（高起・核なし）にする。

    C++ の `ResetInvalidKeihanPhrases`（mecari/keihan/two_stage_analyzer.cc）と同じ判定: 部分の核の位置は変換器の数え方
    （`wiktionary.morae`、C++ の `KeihanMoraCount`）で ! の前の拍の数、句の長さと核は `length_in_mora` で数える。
    核が部分の拍の数を超える（拍のない部分に核がある）か、低起で核が句の 1 拍目（L1）なら H0。句の切れ目・読みはそのまま。"""
    from .evaluate import iter_tokens
    from .silver import _SILENCE
    from .wiktionary import morae

    toks = []
    pos_end = 0
    for mt in iter_tokens(line):
        toks.append((mt.group(1), mt.group(2).split()))
        pos_end = mt.end()
    tail = line[pos_end:]
    phrases: list[list[tuple[int, int]]] = []
    for ti, (_, units) in enumerate(toks):
        for ui, u in enumerate(units):
            if _SILENCE.match(u):
                continue
            if u.startswith("^") or not phrases:
                phrases.append([])
            phrases[-1].append((ti, ui))
    reset = 0
    for ph in phrases:
        length = nucleus = 0
        writable = True
        for ti, ui in ph:
            body = _unit_body(toks[ti][1][ui])
            moras = length_in_mora(body.replace("!", ""))
            if "!" in body:
                t = morae(body.partition("!")[0])
                if t > moras:
                    writable = False
                if nucleus == 0 and t:
                    nucleus = length + t
            length += moras
        low = toks[ph[0][0]][1][ph[0][1]].startswith("^L")
        if writable and not (low and nucleus and min(nucleus, length) == 1):
            continue
        reset += 1
        for ti, ui in ph:
            u = toks[ti][1][ui]
            toks[ti][1][ui] = ("^" if u.startswith("^") else "") + _unit_body(u).replace("!", "")
    if not reset:
        return line
    return "".join(f"{prefix}({' '.join(units)})" for prefix, units in toks) + tail


class _Recorder:
    def __init__(self, conv):
        self.conv = conv
        self.calls: list[tuple[str, str, int, int]] = []

    def predict(self, surface, reading, m, acc, pos, info):
        self.calls.append((surface, reading, m, acc))
        return self.conv.predict(surface, reading, m, acc, pos, info)


def golden_word_rows(conv, pairs, stage1_lines: Sequence[str], table: dict[str, bool],
                     fallback: frozenset[str]) -> list[tuple[str, str, int, int, str]]:
    """(表層, 読み, 拍数, 東京の核, ラベル) の行。Wiktionary の対（学習のときと同じ入力）と、文に付けるときに
    変換器に渡した入力（評価文のトークン）。重複は除く。"""
    from .evaluate import iter_tokens, token_surface
    from .silver import is_silence_unit
    from .wiktionary import morae

    rows: list[tuple[str, str, int, int, str]] = []
    seen = set()

    def add(s, r, m, a):
        key = (s, r, m, a)
        if key not in seen:
            seen.add(key)
            rows.append((s, r, m, a, conv.predict(s, r, m, a, "", None)))

    for p in pairs:
        add(p.page, p.reading, p.morae, p.tokyo_acc)
    rec = _Recorder(conv)
    for ln in stage1_lines:
        cpp_label_sentence(ln, rec, table, fallback)
        # トークンを 1 語として（全部の読み、最初の核）
        for mt in iter_tokens(ln):
            units = mt.group(2).split()
            reading, nuc, m = "", 0, 0
            for u in units:
                if is_silence_unit(u):
                    continue  # 無音の単位は読みにも拍にも入れない（文の付け方と同じ）
                u = u[2:] if u.startswith("^L") else u[1:] if u.startswith("^") else u
                head = u.partition("!")[0]
                if "!" in u and not nuc:
                    nuc = m + morae(head)
                u = u.replace("!", "")
                reading += u
                m += morae(u)
            if units:
                rec.calls.append((token_surface(mt.group(1)), reading, m, nuc))
    for s, r, m, a in rec.calls:
        add(s, r, m, a)
    return rows


def write_golden_words(rows, path: str | Path) -> None:
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("# 自動生成: keihan_tools.converter_cpp golden。表層\t読み\t拍数\t東京の核\t京阪式ラベル（Python の変換器）\n")
        f.write("# Wiktionary（CC BY-SA 4.0、data/keihan/LICENSE-DATA.md）の train 側の語と、評価文 100 件のトークン\n")
        for s, r, m, a, lab in rows:
            f.write(f"{s}\t{r}\t{m}\t{a}\t{lab}\n")


def write_golden_sentences(rows, path: str | Path) -> None:
    """(id, 1 段目の mcorpus, Python の C++ 版の付け方の結果) の TSV。"""
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("# 自動生成: keihan_tools.converter_cpp golden。id\t1 段目（公開モデル）の mcorpus\t京阪式（cpp_label_sentence）\n")
        for i, s1, out in rows:
            f.write(f"{i}\t{s1}\t{out}\n")


# ---------------------------------------------------------------- CLI
def _function_table_cmd(a) -> None:
    import importlib.metadata as md

    from .converter import mecab_nodes
    from .silver import build_function_surface_table, function_surface_counts, load_function_words, \
        write_function_surfaces

    lines = []
    for path in a.input:
        with open(path, encoding="utf-8") as f:
            lines.extend(json.loads(ln)["mcorpus"] for ln in f if ln.strip())
    counts = function_surface_counts(lines, mecab_nodes, load_function_words())
    table = build_function_surface_table(counts, load_function_words(), a.alpha)
    src = (f"自動生成: keihan_tools.converter_cpp function-table。{a.source}（{len(lines)} 文）の 1 段目の出力で、句の中の"
           f"トークン（句頭でないもの）を文脈の中の MeCab（mecab-python3 {md.version('mecab-python3')}、"
           f"unidic-lite {md.version('unidic-lite')}）で助詞・助動詞か判定し、表層ごとの多数の側が function_words.txt"
           f"（UniDic の品詞から作った閉じたリスト）と違い、かつ 0.5 に対する片側の正確な二項検定で p < {a.alpha} の"
           f"ものだけを残した表（それ以外は閉じたリストのまま）")
    write_function_surfaces(table, a.out, src)
    tot = sum(t for _, t in counts.values())
    agree_list = sum(f if s in load_function_words() else t - f for s, (f, t) in counts.items())
    agree_table = sum(max(f, t - f) if s in table else (f if s in load_function_words() else t - f)
                      for s, (f, t) in counts.items())
    print(json.dumps({"sentences": len(lines), "tokens": tot, "surfaces": len(counts), "table": len(table),
                      "agree_closed_list": agree_list / tot, "agree_with_table": agree_table / tot},
                     ensure_ascii=False))


def _generate_cmd(a) -> None:
    generate(a.converter, a.function_surfaces, a.function_words, a.out)
    print(a.out)


def _golden_cmd(a) -> None:
    from .evaluate import read_split, run_public_model
    from .silver import load_function_words, read_function_surfaces
    from .wiktionary import read_pairs_tsv

    conv = Converter.load(a.converter)
    table = read_function_surfaces(a.function_surfaces)
    fallback = load_function_words(a.function_words)
    wd = os.path.join(a.data_dir, "wiktionary")
    split = read_split(os.path.join(wd, "split.tsv"))
    train = [p for p in read_pairs_tsv(os.path.join(wd, "pairs.tsv")) if split.get(p.reading) == "train"]
    rows = [json.loads(ln) for ln in open(a.eval_jsonl, encoding="utf-8") if ln.strip()]
    stage1 = run_public_model([r["text"] for r in rows], a.model, a.bin_dir)
    words = golden_word_rows(conv, train, stage1, table, fallback)
    write_golden_words(words, a.out_words)
    sents = [(r["id"], s1, cpp_label_sentence(s1, conv, table, fallback)) for r, s1 in zip(rows, stage1)]
    write_golden_sentences(sents, a.out_sentences)
    print(json.dumps({"words": len(words), "train_pairs": len(train), "sentences": len(sents)}, ensure_ascii=False))


def main(argv: list[str] | None = None) -> None:
    import argparse

    from .evaluate import DEFAULT_BIN_DIR

    rd = os.path.join(DEFAULT_DATA_DIR, "rules")
    ap = argparse.ArgumentParser(prog="keihan-converter-cpp", description="変換器の C++ の生成（E2c）")
    sub = ap.add_subparsers(dest="cmd", required=True)
    t = sub.add_parser("function-table", help="機能語の表層の表（function_surfaces.tsv）を作る")
    t.add_argument("--input", nargs="+", required=True, help="mcorpus（1 段目の分割と句頭）を持つ jsonl")
    t.add_argument("--source", default="Wikipedia の文", help="出典の説明（TSV の先頭の行に書く）")
    t.add_argument("--alpha", type=float, default=0.05,
                   help="閉じたリストを上書きする有意水準（片側の正確な二項検定、0.5 に対して）")
    t.add_argument("--out", default=os.path.join(rd, "function_surfaces.tsv"))
    t.set_defaults(fn=_function_table_cmd)
    g = sub.add_parser("generate", help="mecari/keihan/tokyo_to_keihan_converter.cc を作る")
    g.add_argument("--converter", default=os.path.join(rd, "converter_cpp.json"))
    g.add_argument("--function-surfaces", default=os.path.join(rd, "function_surfaces.tsv"))
    g.add_argument("--function-words", default=os.path.join(rd, "function_words.txt"))
    g.add_argument("--out", default=str(CPP_OUT))
    g.set_defaults(fn=_generate_cmd)
    o = sub.add_parser("golden", help="Python と C++ の突き合わせの正解の TSV を作る（公開モデルが要る）")
    o.add_argument("--model", required=True, help="1 段目の公開モデル")
    o.add_argument("--bin-dir", default=DEFAULT_BIN_DIR)
    o.add_argument("--data-dir", default=DEFAULT_DATA_DIR)
    o.add_argument("--converter", default=os.path.join(rd, "converter_cpp.json"))
    o.add_argument("--function-surfaces", default=os.path.join(rd, "function_surfaces.tsv"))
    o.add_argument("--function-words", default=os.path.join(rd, "function_words.txt"))
    o.add_argument("--eval-jsonl", default=os.path.join(DEFAULT_DATA_DIR, "eval", "claude_eval_sentences.jsonl"))
    o.add_argument("--out-words", default=str(TESTDATA / "converter_golden_words.tsv"))
    o.add_argument("--out-sentences", default=str(TESTDATA / "converter_golden_sentences.tsv"))
    o.set_defaults(fn=_golden_cmd)
    a = ap.parse_args(argv)
    a.fn(a)


if __name__ == "__main__":
    main()
