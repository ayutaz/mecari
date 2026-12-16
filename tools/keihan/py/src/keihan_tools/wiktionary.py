# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""ja.wiktionary の {{ja-accent-common|region=京阪|...}} から京阪式アクセントを抽出する。

テンプレートの意味（テンプレート:ja-accent-common の実装に準拠）:
  a: [高↘][低]          先頭が高 → 高起。核は第1区間の拍数
  n: [低][高↘][低]      第1区間が空なら高起、あれば低起。核は第1+第2区間の拍数
  o: [低][高↘]          同上。核は第1+第2区間の拍数
  h: [低][高]           第1区間が空なら高起、あれば低起。核なし（0）
ラベルは上野式（H0, H1, H2.., L0, L2, L3..）。L1 は存在しない。
"""
from __future__ import annotations

import bz2
import html
import os
import random
import re
import sys
import xml.etree.ElementTree as ET
from dataclasses import dataclass
from typing import Iterable, Literal

SMALL = set("ゃゅょぁぃぅぇぉゎャュョァィゥェォヮ")
REGIONS = ("京阪", "京都", "大阪", "関西")
TPL = re.compile(r"\{\{ja-accent-common\|([^{}]*)\}\}")
HEADING = re.compile(r"^=+\s*(.+?)\s*=+\s*$", re.M)
POS_NAMES = {
    "名詞", "固有名詞", "代名詞", "動詞", "形容詞", "形容動詞", "副詞", "連体詞", "接続詞",
    "感動詞", "助詞", "助動詞", "接頭辞", "接尾辞", "接辞", "数詞", "略語", "成句", "慣用句",
    "句", "熟語", "語句", "形態素", "造語成分", "漢字",
}


@dataclass(frozen=True)
class KeihanEntry:
    reading: str
    label: str
    pos: str
    page: str


_LONG_MARK_VARIANTS = str.maketrans({"－": "ー", "‐": "ー", "−": "ー", "ｰ": "ー"})


def kata2hira(s: str) -> str:
    s = s.translate(_LONG_MARK_VARIANTS)
    return "".join(chr(ord(c) - 0x60) if "ァ" <= c <= "ヶ" else c for c in s)


def morae(s: str) -> int:
    return sum(1 for c in s if c not in SMALL and not c.isspace())


def _parse_args(argstr: str) -> tuple[dict[str, str], list[str]]:
    named: dict[str, str] = {}
    pos: list[str] = []
    for a in argstr.split("|"):
        if "=" in a:
            k, v = a.split("=", 1)
            named[k.strip()] = v.strip()
        else:
            pos.append(a.strip())
    return named, pos


def keihan_label(typ: str, segs: list[str]) -> tuple[str, str] | None:
    """(読み, 上野式ラベル) を返す。不正な指定は None。"""
    typ = {"atamadaka": "a", "nakadaka": "n", "odaka": "o", "heiban": "h"}.get(typ, typ)
    s = [kata2hira(x) for x in segs] + ["", "", ""]
    if typ == "a":
        if not s[0]:
            return None
        return s[0] + s[1], "H%d" % morae(s[0])
    if typ in ("n", "o"):
        if not s[1]:
            return None
        reg = "L" if s[0] else "H"
        reading = s[0] + s[1] + (s[2] if typ == "n" else "")
        return reading, "%s%d" % (reg, morae(s[0] + s[1]))
    if typ == "h":
        if not s[1]:
            return None
        return s[0] + s[1], ("L" if s[0] else "H") + "0"
    return None


POS_TEMPLATES = {
    "noun": "名詞", "proper noun": "固有名詞", "pronoun": "代名詞", "verb": "動詞",
    "adjective": "形容詞", "adjectivenoun": "形容動詞", "adverb": "副詞",
    "adnominal": "連体詞", "conjunction": "接続詞", "interjection": "感動詞",
    "particle": "助詞", "auxiliary verb": "助動詞", "prefix": "接頭辞", "suffix": "接尾辞",
    "numeral": "数詞", "idiom": "成句", "phrase": "句", "proverb": "成句",
}


def _heading_pos(raw: str) -> str:
    name = raw.strip()
    if name.startswith("{{") and name.endswith("}}"):
        name = POS_TEMPLATES.get(name[2:-2].split("|")[0].strip().lower(), "")
    return name if name in POS_NAMES else ""


def _pos_at(text: str, offset: int) -> str:
    """テンプレート位置の品詞見出し。直後の品詞見出しを優先、なければ直前。"""
    before, after = "", ""
    for m in HEADING.finditer(text):
        pos = _heading_pos(m.group(1))
        if not pos:
            continue
        if m.start() >= offset:
            after = pos
            break
        before = pos
    return after or before


def parse_accent_template(wikitext: str, page: str = "") -> list[KeihanEntry]:
    out = []
    for m in TPL.finditer(wikitext):
        named, pos = _parse_args(m.group(1))
        if named.get("region", "") not in REGIONS:
            continue
        r = keihan_label(pos[0] if pos else "", pos[1:])
        if r:
            out.append(KeihanEntry(r[0], r[1], _pos_at(wikitext, m.start()), page))
    return out


@dataclass(frozen=True)
class Pair:
    """(東京の核, 京阪ラベル) の対。同じページの ja-pron(東京) と ja-accent-common(京阪) を読みで結びつけたもの。"""

    reading: str
    morae: int
    tokyo_acc: int
    label: str
    page: str = ""


JA_PRON = re.compile(r"\{\{ja-pron\|([^{}]*)\}\}")
_ACC_KEY = re.compile(r"acc\d*")


def parse_tokyo_acc(wikitext: str) -> list[tuple[str, int]]:
    """{{ja-pron|読み|acc=N|...}} の (読み, 東京の核 N)。方言指定 (accN_loc) 付きは除く。"""
    out = []
    for m in JA_PRON.finditer(wikitext):
        named, pos = _parse_args(m.group(1))
        reading = kata2hira(pos[0]) if pos else ""
        for k, v in named.items():
            if _ACC_KEY.fullmatch(k) and v.isdigit() and not named.get(k + "_loc"):
                out.append((reading, int(v)))
    return out


def extract_pairs_from_page(wikitext: str, page: str = "") -> list[Pair]:
    """京阪項目ごとに、同じ読みの東京の核がちょうど 1 種類のときだけ対にする。

    ja-pron の読みが空なら見出し語の拍数が一致するものを採る（試作 wikt_keihan.py と同じ）。
    """
    tokyo = parse_tokyo_acc(wikitext)
    pairs = []
    for e in parse_accent_template(wikitext, page):
        m = morae(e.reading)
        accs = {a for r, a in tokyo if r == e.reading or (not r and morae(page) == m)}
        if len(accs) == 1:
            pairs.append(Pair(e.reading, m, accs.pop(), e.label, page))
    # 同じページの品詞違いで同一の (読み, 東京の核, ラベル) が重なる分は 1 件に数える
    return list(dict.fromkeys(pairs))


def split_entries(
    entries: Iterable[KeihanEntry], seed: int = 20261215, heldout: float = 0.2
) -> dict[str, Literal["train", "heldout"]]:
    """読み単位で分割する。キーは読み。"""
    readings = sorted({e.reading for e in entries})
    random.Random(seed).shuffle(readings)
    n_held = round(len(readings) * heldout)
    return {r: ("heldout" if i < n_held else "train") for i, r in enumerate(readings)}


def iter_pages(dump: str):
    """ns=0 のページの (title, text) を返す。"""
    with bz2.open(dump, "rb") as f:
        for _, el in ET.iterparse(f):
            if el.tag.endswith("}page") or el.tag == "page":
                ns = el.find("{*}ns")
                if ns is not None and ns.text == "0":
                    t = el.findtext("{*}title") or ""
                    txt = el.findtext("{*}revision/{*}text") or ""
                    yield t, html.unescape(txt)
                el.clear()


def extract(dump: str) -> list[KeihanEntry]:
    entries: list[KeihanEntry] = []
    for title, text in iter_pages(dump):
        if "ja-accent-common" in text:
            entries += parse_accent_template(text, page=title)
    return entries


def extract_pairs(dump: str) -> list[Pair]:
    pairs: list[Pair] = []
    for title, text in iter_pages(dump):
        if "ja-accent-common" in text:
            pairs += extract_pairs_from_page(text, title)
    return pairs


def write_pairs_tsv(pairs: list[Pair], path: str) -> None:
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as o:
        o.write("page\treading\tmorae\ttokyo_acc\tlabel\n")
        for p in pairs:
            o.write(f"{p.page}\t{p.reading}\t{p.morae}\t{p.tokyo_acc}\t{p.label}\n")


def read_pairs_tsv(path: str) -> list[Pair]:
    with open(path, encoding="utf-8") as f:
        rows = [ln.rstrip("\n").split("\t") for ln in f][1:]
    return [Pair(r[1], int(r[2]), int(r[3]), r[4], r[0]) for r in rows if len(r) == 5]


def write_tsvs(entries: list[KeihanEntry], outdir: str) -> dict[str, str]:
    os.makedirs(outdir, exist_ok=True)
    sp = split_entries(entries)
    with open(os.path.join(outdir, "keihan_entries.tsv"), "w", encoding="utf-8", newline="\n") as o:
        o.write("page\treading\tlabel\tpos\n")
        for e in entries:
            o.write(f"{e.page}\t{e.reading}\t{e.label}\t{e.pos}\n")
    with open(os.path.join(outdir, "split.tsv"), "w", encoding="utf-8", newline="\n") as o:
        o.write("reading\tsplit\n")
        for r in sorted(sp):
            o.write(f"{r}\t{sp[r]}\n")
    return sp


def main(argv: list[str] | None = None) -> None:
    dump, outdir = (argv or sys.argv[1:])[:2]
    entries = extract(dump)
    sp = write_tsvs(entries, outdir)
    pairs = extract_pairs(dump)
    write_pairs_tsv(pairs, os.path.join(outdir, "pairs.tsv"))
    print(f"pairs={len(pairs)}")
    h = sum(1 for v in sp.values() if v == "heldout")
    print(f"entries={len(entries)} readings={len(sp)} train={len(sp) - h} heldout={h}")


if __name__ == "__main__":
    main()
