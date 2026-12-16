# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""東京式の型から京阪式ラベル（上野式）への多数決規則。

キー: (拍数の区分 "1"|"2"|"3"|"4+", 東京の型 "heiban"|"atamadaka"|"nakadaka"|"odaka")
値: 京阪の上野式ラベル（H0, H1, L0, L2, ...）。L1 は存在しないので出さない。

規則はデータ（Wiktionary の対）だけから作る。Claude の知識や文献の対応表は規則に入れない
（類別語彙の文献対応は data/keihan/rules/ruibetsu_sources.md に参考として記録するのみ）。

東京の型の決め方（M 拍の語、東京の核 N）: N=0 平板、N=1 頭高、N=M 尾高、それ以外は中高。
1 拍語は N=1 で頭高（頭高を先に判定）。

規則がないキー（学習側に 1 件もない）のフォールバックは決定的:
  1. その拍数区分の「型を問わない」多数派ラベル
  2. 拍数区分にもデータがなければ H0
同数のときはラベルの辞書順で小さい方（例: H0 が L0 より先）。
"""
from __future__ import annotations

import collections
import os
import random
from typing import Iterable

from .wiktionary import Pair

BUCKETS = ("1", "2", "3", "4+")
TYPES = ("heiban", "atamadaka", "nakadaka", "odaka")  # C++ の tokyo_type は添字 0..3
DEFAULT_LABEL = "H0"

Rules = dict[tuple[str, str], str]

__all__ = [
    "BUCKETS", "TYPES", "Pair", "mora_bucket", "tokyo_type", "fit_majority_rules",
    "fit_from_split", "evaluate", "cross_validate", "write_rules_tsv", "read_rules_tsv", "write_cpp_table",
]


def mora_bucket(m: int) -> str:
    return "4+" if m >= 4 else str(max(m, 1))


def tokyo_type(m: int, acc: int) -> str | None:
    if acc == 0:
        return "heiban"
    if acc == 1:
        return "atamadaka"
    if acc == m:
        return "odaka"
    if 1 < acc < m:
        return "nakadaka"
    return None


def _key(p: Pair) -> tuple[str, str] | None:
    t = tokyo_type(p.morae, p.tokyo_acc)
    return None if t is None else (mora_bucket(p.morae), t)


def _majority(counter: collections.Counter) -> str:
    return min(counter, key=lambda lab: (-counter[lab], lab))


def fit_majority_rules(pairs: Iterable[Pair], fill: bool = True) -> Rules:
    """多数決規則。fill=True なら 4x4 の全キーをフォールバックで埋める。"""
    by_key: dict[tuple[str, str], collections.Counter] = collections.defaultdict(collections.Counter)
    by_bucket: dict[str, collections.Counter] = collections.defaultdict(collections.Counter)
    for p in pairs:
        if p.label == "L1":  # 上野式に L1 は無い。入力に紛れても出力しない
            continue
        k = _key(p)
        if k is None:
            continue
        by_key[k][p.label] += 1
        by_bucket[k[0]][p.label] += 1
    rules: Rules = {k: _majority(c) for k, c in by_key.items()}
    if fill:
        for b in BUCKETS:
            fb = _majority(by_bucket[b]) if by_bucket[b] else DEFAULT_LABEL
            for t in TYPES:
                rules.setdefault((b, t), fb)
    return rules


def fit_from_split(pairs: Iterable[Pair], split: dict[str, str], fill: bool = True) -> Rules:
    """split（読み -> train/heldout）の train 側の読みだけで規則を作る。"""
    train = [p for p in pairs if split[p.reading] == "train"]
    return fit_majority_rules(train, fill=fill)


def evaluate(rules: Rules, pairs: Iterable[Pair]) -> dict[str, float]:
    hits = collections.Counter()
    n = 0
    for p in pairs:
        k = _key(p)
        if k is None:
            continue
        n += 1
        pred = rules.get(k)
        if pred is not None:
            hits["label"] += pred == p.label
            hits["register"] += pred[0] == p.label[0]
            hits["nucleus"] += pred[1:] == p.label[1:]
        hits["copy_tokyo_nucleus"] += str(p.tokyo_acc) == p.label[1:]
    out: dict[str, float] = {"n": n}
    for name in ("label", "register", "nucleus", "copy_tokyo_nucleus"):
        out[name] = hits[name] / n if n else 0.0
    return out


def cross_validate(pairs: list[Pair], k: int = 5, seed: int = 0) -> dict[str, float]:
    """読み単位の k 分割交差検証（同じ読みは同じ fold）。全 fold の合計で正解率を返す。"""
    readings = sorted({p.reading for p in pairs})
    random.Random(seed).shuffle(readings)
    fold_of = {r: i % k for i, r in enumerate(readings)}
    hits = collections.Counter()
    n = 0
    for f in range(k):
        train = [p for p in pairs if fold_of[p.reading] != f]
        test = [p for p in pairs if fold_of[p.reading] == f]
        ev = evaluate(fit_majority_rules(train), test)
        n += ev["n"]
        for name in ("label", "register", "nucleus", "copy_tokyo_nucleus"):
            hits[name] += ev[name] * ev["n"]
    out: dict[str, float] = {"n": n}
    for name in ("label", "register", "nucleus", "copy_tokyo_nucleus"):
        out[name] = hits[name] / n if n else 0.0
    return out


def write_rules_tsv(rules: Rules, path: str, pairs: Iterable[Pair] | None = None) -> None:
    """規則表を TSV に書く。pairs を渡すと件数 n と多数派の占有率も付ける。"""
    stats: dict[tuple[str, str], collections.Counter] = collections.defaultdict(collections.Counter)
    for p in pairs or []:
        k = _key(p)
        if k is not None and p.label != "L1":
            stats[k][p.label] += 1
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as o:
        o.write("mora_bucket\ttokyo_type\tlabel\tn\tshare\tsource\n")
        for b in BUCKETS:
            for t in TYPES:
                if (b, t) not in rules:
                    continue
                lab = rules[(b, t)]
                c = stats.get((b, t))
                n = sum(c.values()) if c else 0
                share = f"{c[lab] / n:.3f}" if n else ""
                o.write(f"{b}\t{t}\t{lab}\t{n}\t{share}\t{'majority' if n else 'fallback'}\n")


def read_rules_tsv(path: str) -> Rules:
    """write_rules_tsv が書いた規則表（mora_bucket, tokyo_type, label, ...）を読む。"""
    rules: Rules = {}
    with open(path, encoding="utf-8") as f:
        for ln in list(f)[1:]:
            r = ln.rstrip("\n").split("\t")
            if len(r) >= 3 and r[2] != "L1":
                rules[(r[0], r[1])] = r[2]
    return rules


_CPP_LICENSE = """\
// Copyright 2026 The Mecari Keihan fork contributors.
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

_CPP_HEADER = _CPP_LICENSE + """\
// 自動生成: keihan_tools.rules.write_cpp_table（手で編集しない）。
// 東京式の型 -> 京阪式ラベル（上野式）の多数決規則。Wiktionary の train 側の読みだけから作成。
//
// ライセンスの区分:
// - このファイルのコード（ConvertTokyoToKeihan）は上の Apache License 2.0。
// - 埋め込みの表（kTable）は、ja.wiktionary の編集者（ja.wiktionary contributors）の著作物から派生したデータ
//   （data/keihan/rules/tokyo_to_keihan.tsv と同じ規則）で、CC BY-SA 4.0
//   （https://creativecommons.org/licenses/by-sa/4.0/）で提供する。帰属と改変は data/keihan/LICENSE-DATA.md。
// - このファイルを含むバイナリ（mecari_analyze_main、ウェブデモの WASM など）は、上の表を CC BY-SA 4.0 の
//   条件で頒布することになる（リポジトリ直下の NOTICE を参照）。
//
// このファイルは次のヘッダー（A7 が tokyo_to_keihan_rules.h として用意する）を前提にする。
// 名前空間は付けない（必要なら A7 側で包む）。
//
//   struct KeihanLabel {
//     bool low_onset;  // true: 低起 (L)、false: 高起 (H)
//     int type;        // 核の位置（拍）。0 は核なし（H0/L0）。L1 は存在しない
//   };
//   // tokyo_type: 0=heiban(平板), 1=atamadaka(頭高), 2=nakadaka(中高), 3=odaka(尾高)
//   // 範囲外の mora_count (<1) / tokyo_type は H0 を返す。
//   // 1 拍語は東京の核 1 を頭高(1)として渡すこと（尾高にしない）。
//   // 核の位置は mora_count を超えないよう丸める。
//   KeihanLabel ConvertTokyoToKeihan(int mora_count, int tokyo_type);
//
// 規則のないキーは、拍数区分の「型を問わない」多数派、それも無ければ H0 で埋めてある。
#include "tokyo_to_keihan_rules.h"

namespace {

// kTable[拍数区分: 1,2,3,4+][東京の型: heiban,atamadaka,nakadaka,odaka]
const KeihanLabel kTable[4][4] = {
"""


def write_cpp_table(rules: Rules, path: str) -> None:
    rows = []
    for b in BUCKETS:
        cells = []
        for t in TYPES:
            lab = rules.get((b, t), DEFAULT_LABEL)
            assert lab[0] in "HL" and lab[1:].isdigit() and lab != "L1", lab
            cells.append("{%s, %d}" % ("true" if lab[0] == "L" else "false", int(lab[1:])))
        rows.append("    {" + ", ".join(cells) + "},  // " + b + " 拍")
    body = "\n".join(rows)
    src = (
        _CPP_HEADER + body + "\n};\n\n}  // namespace\n\n"
        "KeihanLabel ConvertTokyoToKeihan(int mora_count, int tokyo_type) {\n"
        "  if (mora_count < 1 || tokyo_type < 0 || tokyo_type > 3) return {false, 0};\n"
        "  const int bucket = mora_count >= 4 ? 3 : mora_count - 1;\n"
        "  KeihanLabel label = kTable[bucket][tokyo_type];\n"
        "  if (label.type > mora_count) label.type = mora_count;\n"
        "  return label;\n"
        "}\n"
    )
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as o:
        o.write(src)


def main(argv: list[str] | None = None) -> None:
    """python -m keihan_tools.rules DATA_DIR  (DATA_DIR = data/keihan)。

    wiktionary/pairs.tsv と split.tsv を読み、train 側だけで規則を作って
    rules/tokyo_to_keihan.tsv、rules/tokyo_to_keihan_rules.cc、rules/metrics.json を書く。
    """
    import json
    import sys

    from .wiktionary import read_pairs_tsv

    data = (argv or sys.argv[1:])[0]
    pairs = read_pairs_tsv(os.path.join(data, "wiktionary", "pairs.tsv"))
    with open(os.path.join(data, "wiktionary", "split.tsv"), encoding="utf-8") as f:
        split = dict(ln.rstrip("\n").split("\t") for ln in list(f)[1:])
    train = [p for p in pairs if split[p.reading] == "train"]
    held = [p for p in pairs if split[p.reading] == "heldout"]
    rules = fit_from_split(pairs, split)
    out = os.path.join(data, "rules")
    write_rules_tsv(rules, os.path.join(out, "tokyo_to_keihan.tsv"), train)
    write_cpp_table(rules, os.path.join(out, "tokyo_to_keihan_rules.cc"))
    metrics = {
        "pairs_total": len(pairs), "pairs_train": len(train), "pairs_heldout": len(held),
        "cv5_train": cross_validate(train, k=5, seed=20261215),
        "heldout": evaluate(rules, held),
    }
    with open(os.path.join(out, "metrics.json"), "w", encoding="utf-8", newline="\n") as o:
        json.dump(metrics, o, ensure_ascii=False, indent=1)
        o.write("\n")
    print(json.dumps(metrics, ensure_ascii=False, indent=1))


if __name__ == "__main__":
    main()
