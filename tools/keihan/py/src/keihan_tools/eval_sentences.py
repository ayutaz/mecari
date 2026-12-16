# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""評価文（Claude が書いた関西弁の文。評価専用・学習禁止）の確認項目と金データ。

流れ:
  1. data/keihan/eval/claude_eval_sentences.jsonl（各行 source="claude", train_forbidden=true）
  2. データ側クローンの `keihan-eval phrase-baseline`（B0）で mcorpus を作る
  3. `items`: B0 の mcorpus をモーラごとの高低（H/L）と句頭（meta.starts）にして、確認ページの eval_sentence 項目にする
  4. ユーザーが確認ページで高低と句の区切りを直す → review_results.json（ng は corrected と starts を持つ）
  5. `gold`: 確認結果をそのまま data/keihan/eval/gold_pitch.jsonl に保存し（これが正）、
     mcorpus 記法に直したものを data/keihan/eval/gold.mcorpus に書く

mcorpus 記法: `^` 高起の句頭、`^L` 低起の句頭、`!` 直前の拍が核、`_N` 核 N（読むだけ。書くときは `!`）。

句の高低（表示の規則。低起の上がり目は弁別的でないので、ここで決めて確認者が直す）:
  - 高起・核なし: 全部 H。高起・核 k: 1..k が H、その後 L。
  - 低起・核 k（k >= 2）: 1..k-1 が L、k が H、その後 L。低起で核 1 は無い（ValueError）。
  - 低起・核なし: 最後の拍だけ H（句末で上がる）。1 拍の句は L。

高低と句頭から記法に戻すとき（逆変換。B0 の値は使わない）:
  - 句の区切りは確認者の starts（拍の位置）だけを使う。高低から区切りを推測しない。
  - 句の最初の拍が H なら高起、L なら低起。
  - 核は、句の中で最初に H→L と下がる所の直前の H。下がらなければ核なし（平板）。
  - 下がらずに句末が H の句は、平板と句末核のどちらとも読める（ambiguous_final）。gold.mcorpus には平板として書き、
    gold_pitch.jsonl の ambiguous_final に句の番号を残す。採点側はその句で核 0 と核 m（句の拍数）の両方を正解とすること。
  - 句の中で下がった後にまた上がるときは、最初の下がりを核とし、警告を出す（区切り忘れの可能性）。
"""
from __future__ import annotations

import argparse
import collections
import json
import re
import sys
from pathlib import Path

from .review_items import make_items, write_jsonl

SMALL = set("ゃゅょぁぃぅぇぉゎャュョァィゥェォヮ")
_TOKEN = re.compile(r"([^()]*)\(([^()]*)\)")
_UNDERSCORE = re.compile(r"_(\d+)")


def split_morae(s: str) -> list[str]:
    """かなの列を拍に分ける（小書きのゃゅょ等は前の拍に付ける。ん・ー・っ は 1 拍）。"""
    out: list[str] = []
    for c in s:
        if c.isspace():
            continue
        if c in SMALL and out:
            out[-1] += c
        else:
            out.append(c)
    return out


def phrase_pitch(m: int, low: bool, k: int) -> str:
    k = min(k, m)
    if not low:
        return "H" * m if k == 0 else "H" * k + "L" * (m - k)
    if k == 1:
        raise ValueError("低起で核 1 は表せない（1 拍目が高くなり高起と同じになる）")
    if k == 0:
        return "L" if m == 1 else "L" * (m - 1) + "H"
    return "L" * (k - 1) + "H" + "L" * (m - k)


# ---------------------------------------------------------------- mcorpus を読む
def _parse(line: str):
    """[(prefix, [unit])], tail。unit = {morae, new, low, nuc(単位内の ! の位置 or None), abs(_N or None)}"""
    toks = []
    end = 0
    for mt in _TOKEN.finditer(line):
        units = []
        for u in mt.group(2).split():
            new = low = False
            if u.startswith("^L"):
                u, new, low = u[2:], True, True
            elif u.startswith("^"):
                u, new = u[1:], True
            absn = None
            um = _UNDERSCORE.search(u)
            if um:
                absn = int(um.group(1))
                u = _UNDERSCORE.sub("", u)
            nuc = None
            if "!" in u:
                nuc = len(split_morae(u.partition("!")[0]))
                u = u.replace("!", "")
            units.append({"morae": split_morae(u), "new": new, "low": low, "nuc": nuc, "abs": absn})
        toks.append((mt.group(1), units))
        end = mt.end()
    return toks, line[end:]


def _phrases_of(toks) -> list[tuple[int, int, bool, int]]:
    ph: list[list] = []  # [start, length, low, nucleus]
    pos = 0
    for _, units in toks:
        for u in units:
            if u["new"] or not ph:
                ph.append([pos, 0, u["low"], 0])
            cur = ph[-1]
            nuc = u["abs"] if u["abs"] else (cur[1] + u["nuc"] if u["nuc"] else 0)
            if nuc and not cur[3]:
                cur[3] = nuc
            cur[1] += len(u["morae"])
            pos += len(u["morae"])
    return [tuple(p) for p in ph]


def mcorpus_phrases(line: str) -> list[tuple[int, int, bool, int]]:
    """(句頭の拍位置, 句の拍数, 低起か, 核 0=なし) のリスト。"""
    return _phrases_of(_parse(line)[0])


def mcorpus_starts(line: str) -> list[int]:
    """句頭の拍位置（0 始まり）。"""
    return [s for s, _, _, _ in mcorpus_phrases(line)]


def mcorpus_to_pitch(line: str) -> tuple[list[str], str]:
    toks, _ = _parse(line)
    moras = [m for _, units in toks for u in units for m in u["morae"]]
    pitch = "".join(phrase_pitch(m, low, k) for _, m, low, k in _phrases_of(toks))
    return moras, pitch


# ---------------------------------------------------------------- 高低＋句頭 → 句
def _norm_starts(starts, n: int) -> list[int]:
    try:
        st = sorted({int(s) for s in starts})
    except (TypeError, ValueError):
        raise ValueError(f"starts は拍の位置（整数）のリスト: {starts!r}")
    if not st or st[0] != 0:
        raise ValueError(f"starts には 0（文頭）が必要: {starts!r}")
    if st[-1] >= n:
        raise ValueError(f"starts が拍数 {n} を超える: {starts!r}")
    return st


def label_phrases(pitch: str, starts) -> list[dict]:
    """確認者の高低と句頭だけから、句ごとの {start, m, low, nucleus, ambiguous, rise_after_fall} を返す。"""
    if not pitch or set(pitch) - {"H", "L"}:
        raise ValueError(f"高低は H/L だけ: {pitch!r}")
    st = _norm_starts(starts, len(pitch))
    out = []
    for i, s in enumerate(st):
        e = st[i + 1] if i + 1 < len(st) else len(pitch)
        seg = pitch[s:e]
        fall = next((j for j in range(len(seg) - 1) if seg[j] == "H" and seg[j + 1] == "L"), None)
        nucleus = fall + 1 if fall is not None else 0
        rise = fall is not None and "H" in seg[fall + 1:]
        out.append({"start": s, "m": len(seg), "low": seg[0] == "L", "nucleus": nucleus,
                    "ambiguous": fall is None and seg[-1] == "H", "rise_after_fall": rise})
    return out


def pitch_to_mcorpus(b0_line: str, pitch: str, starts) -> str:
    """B0 の mcorpus 行の表層・読みに、確認者の高低と句頭で ^ / ^L / ! を付け直す（B0 の句頭・核は使わない）。"""
    toks, tail = _parse(b0_line)
    total = sum(len(u["morae"]) for _, units in toks for u in units)
    if len(pitch) != total:
        raise ValueError(f"高低の長さ {len(pitch)} が拍数 {total} と違う: {b0_line}")
    phrases = label_phrases(pitch, starts)
    heads = {p["start"]: p["low"] for p in phrases}
    nuclei = {p["start"] + p["nucleus"] - 1 for p in phrases if p["nucleus"]}
    parts = []
    g = 0
    for prefix, units in toks:
        outs = []
        for u in units:
            s = ""
            for i, mo in enumerate(u["morae"]):
                if g in heads:
                    if i > 0:
                        s += " "
                    s += "^L" if heads[g] else "^"
                s += mo
                if g in nuclei:
                    s += "!"
                g += 1
            outs.append(s)
        parts.append(f"{prefix}({' '.join(outs)})")
    return "".join(parts) + tail


# ---------------------------------------------------------------- 文ファイル・項目・金データ
def load_sentences(path) -> list[dict]:
    rows = []
    with open(path, encoding="utf-8") as f:
        for n, ln in enumerate(f, 1):
            if not ln.strip():
                continue
            d = json.loads(ln)
            if d.get("source") != "claude" or d.get("train_forbidden") is not True:
                raise ValueError(f"{path}:{n}: source=claude と train_forbidden=true が必須")
            if not d.get("id") or not d.get("text") or not d.get("tags"):
                raise ValueError(f"{path}:{n}: id, text, tags が必須")
            rows.append(d)
    ids = [d["id"] for d in rows]
    dup = [i for i, c in collections.Counter(ids).items() if c > 1]
    if dup:
        raise ValueError(f"id の重複: {dup}")
    return rows


def build_entries(sentences: list[dict], b0_lines: list[str]) -> list[dict]:
    if len(sentences) != len(b0_lines):
        raise ValueError(f"文 {len(sentences)} と B0 {len(b0_lines)} の行数が違う")
    entries = []
    for s, b0 in zip(sentences, b0_lines):
        moras, pitch = mcorpus_to_pitch(b0)
        reading = "".join(moras)
        if "reading" in s and s["reading"] != reading:
            raise ValueError(f"{s['id']}: 読み {s['reading']} が B0 の読み {reading} と違う")
        entries.append({"text": s["text"], "moras": moras,
                        "candidates": [{"generator": "b0", "pitch": pitch}],
                        "meta": {"sid": s["id"], "b0": b0, "tags": list(s.get("tags", [])),
                                 "starts": mcorpus_starts(b0)}})
    return entries


def build_gold(items: list[dict], results: list[dict], allow_partial: bool = False):
    """確認結果から (gold.mcorpus の行, 文, gold_pitch.jsonl のレコード, 警告) を項目の順で返す。

    ok は表示どおり（B0 の高低。starts があればそれ、無ければ表示した meta.starts）。
    ng は corrected（高低）と starts（句頭）が必須。未判定があればエラー（allow_partial なら飛ばす）。
    メモ・変更なしの ng・句の中で下がった後に上がる文は警告に出す（人が読んで直す）。
    """
    by_id = {it["id"]: it for it in items if it.get("kind") == "eval_sentence"}
    res: dict[str, dict] = {}
    for r in results:
        rid = r.get("id")
        if rid not in by_id:
            raise ValueError(f"評価文の項目に無い id: {rid}")
        if rid in res:
            raise ValueError(f"結果の id が重複: {rid}")
        if r.get("verdict") not in ("ok", "ng", None):
            raise ValueError(f"{rid}: verdict は ok / ng: {r.get('verdict')}")
        res[rid] = r
    lines, texts, records, warnings, missing = [], [], [], [], []
    for it in items:
        if it["id"] not in by_id:
            continue
        r = res.get(it["id"])
        if not r or not r.get("verdict"):
            missing.append(it["id"])
            continue
        meta = it["meta"]
        b0pitch = it["candidates"][0]["pitch"]
        tag = f"{it['id']}（{meta.get('sid', '')}）{it['text']}"
        if r["verdict"] == "ok":
            pitch = b0pitch
            starts = r.get("starts") if r.get("starts") is not None else meta["starts"]
        else:
            pitch = r.get("corrected") or ""
            if len(pitch) != len(meta["moras"]):
                raise ValueError(f"{it['id']}: corrected の長さが拍数と違う: {pitch!r}")
            if r.get("starts") is None:
                raise ValueError(f"{it['id']}: 「違う」の結果に starts（句頭）が無い")
            starts = r["starts"]
        phrases = label_phrases(pitch, starts)
        starts = [p["start"] for p in phrases]
        if r["verdict"] == "ng" and pitch == b0pitch and starts == list(meta["starts"]):
            warnings.append(f"{tag}: 「違う」なのに高低も区切りも変えていない（メモを確認）")
        for n, p in enumerate(phrases):
            if p["rise_after_fall"]:
                seg = "".join(meta["moras"][p["start"]:p["start"] + p["m"]])
                warnings.append(f"{tag}: {n + 1} 番目の句（{seg}）で下がった後にまた上がっている（区切り忘れ？）")
        if (r.get("note") or "").strip():
            warnings.append(f"{tag}: メモ: {r['note'].strip()}")
        lines.append(pitch_to_mcorpus(meta["b0"], pitch, starts))
        texts.append(it["text"])
        records.append({"id": meta.get("sid", it["id"]), "text": it["text"], "moras": list(meta["moras"]),
                        "pitch": pitch, "starts": starts,
                        "ambiguous_final": [n for n, p in enumerate(phrases) if p["ambiguous"]]})
    if missing and not allow_partial:
        raise ValueError(f"未判定が {len(missing)} 件: {missing[:5]}…（--allow-partial で飛ばす）")
    return lines, texts, records, warnings


# ---------------------------------------------------------------- CLI
def _read_lines(path) -> list[str]:
    return [ln for ln in Path(path).read_text(encoding="utf-8").split("\n") if ln.strip()]


def _read_items(path) -> list[dict]:
    return [json.loads(ln) for ln in _read_lines(path)]


def _items_cmd(a) -> None:
    sents = load_sentences(a.sentences)
    entries = build_entries(sents, _read_lines(a.b0))
    items = make_items("eval_sentence", entries)
    write_jsonl(a.out, items)
    print(f"wrote {len(items)} eval_sentence items -> {a.out}")


def _gold_cmd(a) -> None:
    items = _read_items(a.items)
    results = json.loads(Path(a.results).read_text(encoding="utf-8"))
    lines, texts, records, warnings = build_gold(items, results, a.allow_partial)
    out = Path(a.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    txt = Path(a.texts_out) if a.texts_out else out.with_name(out.stem + "_sentences.txt")
    txt.write_text("\n".join(texts) + "\n", encoding="utf-8")
    pj = Path(a.pitch_out) if a.pitch_out else out.with_name(out.stem + "_pitch.jsonl")
    write_jsonl(pj, records)
    for w in warnings:
        print("警告:", w)
    amb = sum(len(r["ambiguous_final"]) for r in records)
    print(f"wrote {len(lines)} gold lines -> {out}（高低の正: {pj}、文: {txt}、"
          f"平板/句末核どちらとも読める句 {amb}、警告 {len(warnings)} 件）")


def _check_cmd(a) -> None:
    sents = load_sentences(a.sentences)
    c = collections.Counter(t for s in sents for t in s["tags"])
    print(f"{len(sents)} sentences")
    for t, n in sorted(c.items(), key=lambda x: (-x[1], x[0])):
        print(f"  {t}\t{n}")
    if a.b0:
        b0 = _read_lines(a.b0)
        if len(b0) != len(sents):
            raise SystemExit(f"B0 の行数 {len(b0)} が文 {len(sents)} と違う")
        out_of_range = []
        for s, ln in zip(sents, b0):
            m = len(mcorpus_to_pitch(ln)[0])
            if not 8 <= m <= 25:
                out_of_range.append((s["id"], m, s["text"]))
        print("morae out of 8..25:", out_of_range or "none")


def main(argv: list[str] | None = None) -> None:
    ap = argparse.ArgumentParser(prog="python -m keihan_tools.eval_sentences")
    sub = ap.add_subparsers(dest="cmd", required=True)
    i = sub.add_parser("items", help="評価文と B0 の mcorpus から確認ページの項目を作る")
    i.add_argument("--sentences", required=True)
    i.add_argument("--b0", required=True, help="keihan-eval phrase-baseline の出力（1 行 1 文、文と同じ順）")
    i.add_argument("--out", required=True)
    i.set_defaults(fn=_items_cmd)
    g = sub.add_parser("gold", help="確認結果（review_results.json）から gold.mcorpus と gold_pitch.jsonl を作る")
    g.add_argument("--items", required=True)
    g.add_argument("--results", required=True)
    g.add_argument("--out", required=True)
    g.add_argument("--texts-out", help="金データと同じ順の文（既定: <out>_sentences.txt）")
    g.add_argument("--pitch-out", help="確認結果の高低と句頭（正。既定: <out>_pitch.jsonl）")
    g.add_argument("--allow-partial", action="store_true")
    g.set_defaults(fn=_gold_cmd)
    c = sub.add_parser("check", help="タグの件数と拍数の範囲を表示")
    c.add_argument("--sentences", required=True)
    c.add_argument("--b0")
    c.set_defaults(fn=_check_cmd)
    a = ap.parse_args(argv)
    a.fn(a)


if __name__ == "__main__":
    main(sys.argv[1:])
