# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""UniDic 見出し（dic.ltsv）への京阪式語彙アクセント型の付与。

出力列（A4 の辞書列契約）:
  keihan_accent:<上野式ラベル>   例 keihan_accent:L2（L1 は出さない）
  keihan_src:rule                規則由来の値にだけ付く。Wiktionary 由来には付けない
付与のない行はバイト単位で入力と同一（行末も保つ）。

付与の優先順位:
  1. Wiktionary 由来: 読みと品詞が一致する項目。heldout の読みには付けない（exclude_heldout=True）
  2. 規則由来: 東京の型（辞書の pron の「_」の後の数字）と拍数から B2 の規則表で決める

Wiktionary の品詞 -> UniDic の品詞（第 1 階層）の対応は WIKT_POS_TO_UNIDIC に明示する。
Wiktionary 値を付ける条件（全て満たすとき）:
  - ページ名が見出しの表層と一致（NFKC 正規化 + カタカナ→ひらがな。辞書に基本形の列は無く、
    活用語は終止形の行だけが対象なので表層が基本形）
  - 固有名詞（UniDic 品詞第 2 階層）ではない（固有名詞は規則由来のみ）
  - 読みと品詞が一致（品詞が一致する項目が無ければ、品詞不明の項目だけを使う。食い違う項目は使わない）
  - 上記の項目のラベルが 1 種類。複数に割れれば付けない（undecided。規則由来は付き得る）
"""
from __future__ import annotations

import collections
import os
import sys
import unicodedata
from dataclasses import dataclass, field
from pathlib import Path
from typing import Iterable

from .rules import Rules, mora_bucket, tokyo_type
from .wiktionary import KeihanEntry, kata2hira, morae, split_entries

# Wiktionary の品詞見出し -> UniDic 第 1 階層。ここに無い見出し（成句、慣用句、句 など）と空は「品詞不明」。
WIKT_POS_TO_UNIDIC: dict[str, str] = {
    "名詞": "名詞",
    "固有名詞": "名詞",
    "数詞": "名詞",  # UniDic では 名詞,数詞
    "代名詞": "代名詞",
    "動詞": "動詞",
    "形容詞": "形容詞",
    "形容動詞": "形状詞",  # UniDic では 形容動詞の語幹が 形状詞
    "副詞": "副詞",
    "連体詞": "連体詞",
    "接続詞": "接続詞",
    "感動詞": "感動詞",
    "助詞": "助詞",
    "助動詞": "助動詞",
    "接頭辞": "接頭辞",
    "接尾辞": "接尾辞",
}

# 規則由来の値を付ける UniDic 品詞。接頭辞・接尾辞・助詞・助動詞・記号は語としてのアクセント型ではないので対象外。
RULE_POS = {"名詞", "代名詞", "動詞", "形容詞", "形状詞", "副詞", "連体詞", "接続詞", "感動詞"}
# 活用する品詞は終止形の行だけを対象にする（Wiktionary の見出しは辞書形）。
INFLECTING_POS = {"動詞", "形容詞", "助動詞"}


@dataclass
class Stats:
    total: int = 0
    wiktionary: int = 0
    rule: int = 0
    none: int = 0
    undecided: int = 0  # 同音で Wiktionary の型を選べなかった行（none/rule のどちらかにも数える）
    heldout_rule_only: int = 0  # heldout の読みに規則由来の値だけを付けた行
    heldout_none: int = 0  # heldout の読みで何も付かなかった行
    tokyo_ambiguous: int = 0  # 東京の型が複数あり、規則の結果が一致しなかった行
    by_pos: dict[str, collections.Counter] = field(default_factory=lambda: collections.defaultdict(collections.Counter))


def _fields(line: str) -> dict[str, str]:
    d: dict[str, str] = {}
    for f in line.split("\t"):
        k, _, v = f.partition(":")
        d.setdefault(k, v)
    return d


def _parse_pron(pron: str) -> tuple[str, list[int] | None]:
    """pron:あー_0,1 -> ("あー", [0, 1])。型が無い・数字以外を含むときは None。"""
    reading, sep, acc = pron.partition("_")
    reading = kata2hira(reading)
    if not sep:
        return reading, None
    try:
        return reading, [int(a) for a in acc.split(",")]
    except ValueError:
        return reading, None


def _eligible(top: str, conj: str, allow: set[str]) -> bool:
    if top not in allow:
        return False
    if top in INFLECTING_POS and not conj.startswith("終止形"):
        return False
    return True


def _norm(s: str) -> str:
    """表層・ページ名の正規化: NFKC（全角半角・互換文字）の後、カタカナをひらがなに（長音記号の異体字も ー に）。"""
    return kata2hira(unicodedata.normalize("NFKC", s))


def _wiktionary_label(
    reading: str, surface: str, top: str, by_reading: dict[str, list[KeihanEntry]]
) -> tuple[str | None, bool]:
    """(ラベル or None, 表層一致の項目でラベルが割れたか)。ページ名が表層と一致する項目だけを使う。"""
    cands = by_reading.get(reading)
    if not cands:
        return None, False
    surf = _norm(surface)
    cands = [e for e in cands if _norm(e.page) == surf]
    same = [e for e in cands if WIKT_POS_TO_UNIDIC.get(e.pos) == top]
    pool = same or [e for e in cands if e.pos not in WIKT_POS_TO_UNIDIC]
    labels = {e.label for e in pool}
    if len(labels) == 1:
        return next(iter(labels)), False
    return None, bool(labels)


def _rule_label(reading: str, accs: list[int], rules: Rules) -> tuple[str | None, bool]:
    """(ラベル or None, 東京の型が複数で不一致か)。"""
    m = morae(reading)
    if m < 1:
        return None, False
    labels = set()
    for a in accs:
        t = tokyo_type(m, a)
        if t is None:
            return None, False
        lab = rules.get((mora_bucket(m), t))
        if lab is None:
            return None, False
        labels.add(lab)
    if len(labels) == 1:
        return next(iter(labels)), False
    return None, True


def annotate_dictionary(
    dic_ltsv: Path,
    entries: Iterable[KeihanEntry],
    rules: Rules,
    out: Path,
    exclude_heldout: bool = True,
    split: dict[str, str] | None = None,
) -> Stats:
    entries = [e for e in entries if e.label != "L1"]
    if split is None:
        split = split_entries(entries)
    by_reading: dict[str, list[KeihanEntry]] = collections.defaultdict(list)
    for e in entries:
        by_reading[e.reading].append(e)

    stats = Stats()
    Path(out).parent.mkdir(parents=True, exist_ok=True)
    with open(dic_ltsv, "rb") as fin, open(out, "wb") as fout:
        for raw in fin:
            stats.total += 1
            body = raw.rstrip(b"\r\n")
            eol = raw[len(body):]
            fields = _fields(body.decode("utf-8"))
            pron = fields.get("pron")
            pos = fields.get("pos", "").split(",")
            top = pos[0]
            conj = pos[5] if len(pos) > 5 else ""
            add = ""
            heldout = False
            undecided = False
            if pron is not None:
                reading, accs = _parse_pron(pron)
                heldout = exclude_heldout and split.get(reading) == "heldout"
                if (not heldout and pos[1:2] != ["固有名詞"]
                        and _eligible(top, conj, set(WIKT_POS_TO_UNIDIC.values()))):
                    lab, undecided = _wiktionary_label(reading, fields.get("surface", ""), top, by_reading)
                    if lab is not None:
                        add = f"\tkeihan_accent:{lab}"
                        stats.wiktionary += 1
                if not add and accs and _eligible(top, conj, RULE_POS):
                    lab, amb = _rule_label(reading, accs, rules)
                    if amb:
                        stats.tokyo_ambiguous += 1
                    if lab is not None:
                        assert lab != "L1"
                        add = f"\tkeihan_accent:{lab}\tkeihan_src:rule"
                        stats.rule += 1
                        if heldout:
                            stats.heldout_rule_only += 1
            if undecided:
                stats.undecided += 1
            kind = "none"
            if add:
                kind = "rule" if add.endswith("keihan_src:rule") else "wiktionary"
            else:
                stats.none += 1
                if heldout:
                    stats.heldout_none += 1
            stats.by_pos[top][kind] += 1
            fout.write(body + add.encode("utf-8") + eol)
    return stats


def write_stats_md(stats: Stats, path: str, extra: str = "") -> None:
    def pct(n: int) -> str:
        return f"{100 * n / stats.total:.1f}%" if stats.total else "-"

    lines = [
        "# 京阪語彙型の UniDic 見出しへの付与 件数",
        "",
        "`keihan_tools.lexicon.annotate_dictionary` を `/root/mecari-build/work/res/dic.ltsv` に適用した結果。",
        "出力 `/root/keihan-work/dic_keihan.ltsv` はコミットしない（UniDic 由来の派生物）。",
        "",
        "## 全体",
        "",
        "| 区分 | 行数 | 割合 |",
        "|---|---|---|",
        f"| 総行数 | {stats.total:,} | 100% |",
        f"| Wiktionary 由来（keihan_accent のみ） | {stats.wiktionary:,} | {pct(stats.wiktionary)} |",
        f"| 規則由来（keihan_accent + keihan_src:rule） | {stats.rule:,} | {pct(stats.rule)} |",
        f"| 付与なし（入力と同一） | {stats.none:,} | {pct(stats.none)} |",
        "",
        f"- 同音で Wiktionary の型を選べなかった行（表層・品詞が一致する項目のラベルが割れて付けなかった）: {stats.undecided:,}",
        f"- heldout の読みの行のうち規則由来だけ付いた行: {stats.heldout_rule_only:,}"
        f"（何も付かなかった行: {stats.heldout_none:,}）。heldout の読みに Wiktionary 由来の値は付けていない",
        f"- 東京の型が複数あり、規則の結果が一致せず規則由来も付けなかった行: {stats.tokyo_ambiguous:,}",
        "",
        "## UniDic 品詞（第 1 階層）別",
        "",
        "| 品詞 | 行数 | Wiktionary 由来 | 規則由来 | 付与なし |",
        "|---|---|---|---|---|",
    ]
    for top, c in sorted(stats.by_pos.items(), key=lambda kv: -sum(kv[1].values())):
        lines.append(f"| {top} | {sum(c.values()):,} | {c['wiktionary']:,} | {c['rule']:,} | {c['none']:,} |")
    lines += [
        "",
        "## 方針",
        "",
        "- Wiktionary 由来は読み＋品詞が一致し、かつページ名が見出しの表層と一致する項目（NFKC 正規化とカタカナ→ひらがなで比較。"
        "辞書に基本形の列は無く、活用語は終止形の行だけを対象にするので表層が基本形）。固有名詞（品詞第 2 階層）には付けず規則由来のみ。品詞の対応は `WIKT_POS_TO_UNIDIC`（lexicon.py）。"
        "活用する品詞（動詞・形容詞・助動詞）は終止形の行だけが対象（Wiktionary の見出しは辞書形）。",
        "- 表層一致かつ品詞一致の項目のラベルが 1 種類なら付与。複数に割れれば Wiktionary 由来は付けない（規則由来は付き得る）。",
        "- 規則由来は B2 の規則表（train 側の読みだけから作成）と、辞書の東京の型・拍数で決める。"
        "名詞・代名詞・副詞・連体詞・接続詞・感動詞・形状詞と、動詞・形容詞の終止形だけが対象。接辞・助詞・助動詞・記号・活用形は付けない。"
        "東京の型が複数（例 `_0,4`）のときは、規則の結果が全て同じ場合だけ付ける。",
        "- 固有名詞も名詞として規則の対象になる。固有名詞のアクセントは普通名詞と傾向が違うので、規則由来の精度は参考値（B2 の評価は Wiktionary の語彙に対するもの）。",
        "- L1 は出力しない。",
        extra,
    ]
    with open(path, "w", encoding="utf-8", newline="\n") as o:
        o.write("\n".join(lines).rstrip("\n") + "\n")


def main(argv: list[str] | None = None) -> None:
    """python -m keihan_tools.lexicon DATA_DIR DIC_LTSV OUT_LTSV [STATS_MD]"""
    from .rules import read_rules_tsv

    a = argv or sys.argv[1:]
    data, dic, out = a[0], a[1], a[2]
    entries = _read_entries(os.path.join(data, "wiktionary", "keihan_entries.tsv"))
    split = _read_split(os.path.join(data, "wiktionary", "split.tsv"))
    rules = read_rules_tsv(os.path.join(data, "rules", "tokyo_to_keihan.tsv"))
    stats = annotate_dictionary(Path(dic), entries, rules, Path(out), split=split)
    print(stats)
    if len(a) > 3:
        write_stats_md(stats, a[3])


def _read_entries(path: str) -> list[KeihanEntry]:
    with open(path, encoding="utf-8") as f:
        rows = [ln.rstrip("\n").split("\t") for ln in f][1:]
    return [KeihanEntry(reading=r[1], label=r[2], pos=r[3], page=r[0]) for r in rows if len(r) == 4]


def _read_split(path: str) -> dict[str, str]:
    with open(path, encoding="utf-8") as f:
        return dict(ln.rstrip("\n").split("\t") for ln in list(f)[1:])


if __name__ == "__main__":
    main()
