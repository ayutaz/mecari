# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""E2（京阪モデルの学習）の学習データの組み立て。

流れ:
  1. 入力（.jsonl / .txt）を build_training_set と同じ規則で検査する（source=claude、train_forbidden、
     許可外の source、JMD は拒否。JMD は非商用なので E2 では使わない）。
  2. 評価文（Claude が書いた 100 文）と 10 字以上の部分文字列を共有する文、同じ text の重複を落とす。
  3. mcorpus の無いレコードを labeler（1 段目の公開モデル + silver.label_sentence）で付与し、
     build_training_set で manifest（claude_records = 0）を作る。
  4. L1（低起で 1 拍目に核）を含むラベルの文を落とす（京阪式では起こらない）。
  5. 固定シードで dev（学習器の epoch 選択用）と train に分け、train から Step 2 用の部分集合を取る。
     それぞれ 1 行 1 文の mcorpus に書き、件数と SHA-256 を e2_manifest.json に記録する。
Wikipedia の文を含む出力はリポジトリの外（作業ディレクトリ）に置くこと。リポジトリには manifest だけを置く。
"""
from __future__ import annotations

import collections
import hashlib
import json
import random
import tempfile
import unicodedata
from dataclasses import dataclass
from pathlib import Path
from typing import Callable

from .build_training_set import _check, _read_records, build_training_set
from .evaluate import parse_mcorpus_line

E2_SOURCES = ("codex", "open-llm", "cpjd", "wikipedia")  # JMD は非商用のため E2 では使わない
OVERLAP_CHARS = 10


@dataclass(frozen=True)
class EvalGrams:
    grams: frozenset[str]  # 評価文の n 字の部分文字列
    shorts: tuple[str, ...]  # n 字に満たない評価文（その文全体を含めば一致とみなす）
    n: int


def normalize_for_overlap(text: str) -> str:
    """評価文との重なりを比べる前の正規化: NFKC（全角・半角をそろえる）のあと、空白と句読点・括弧・記号類
    （Unicode の区分 P*）を除く。長音記号（ー、Lm）や文字そのものは変えない。"""
    t = unicodedata.normalize("NFKC", text)
    return "".join(c for c in t if not c.isspace() and not unicodedata.category(c).startswith("P"))


def ngram_set(texts: list[str], n: int = OVERLAP_CHARS) -> EvalGrams:
    """評価文を正規化（normalize_for_overlap）してから n 字の部分文字列を作る。"""
    texts = [normalize_for_overlap(t) for t in texts]
    grams = frozenset(t[i:i + n] for t in texts for i in range(len(t) - n + 1))
    return EvalGrams(grams, tuple(t for t in texts if 0 < len(t) < n), n)


def eval_overlap(text: str, ev: EvalGrams) -> bool:
    """text が評価文と n 字以上の部分文字列を共有するか。n 字に満たない評価文は、その文全体を含めば真。
    どちらも normalize_for_overlap で正規化して比べる（空白・句読点を挟んだ一致や全角・半角の違いも拾う）。"""
    n = ev.n
    text = normalize_for_overlap(text)
    return any(text[i:i + n] in ev.grams for i in range(len(text) - n + 1)) or any(s in text for s in ev.shorts)


def load_cpjd_osaka(path: str | Path) -> list[str]:
    """CPJD の transcript.txt（`NNN: 文`）から文だけを取る。"""
    out = []
    for ln in Path(path).read_text(encoding="utf-8").splitlines():
        ln = ln.strip()
        if not ln:
            continue
        head, sep, rest = ln.partition(":")
        out.append(rest.strip() if sep and head.strip().isdigit() else ln)
    return out


def has_l1(mcorpus_line: str) -> bool:
    phrases, _ = parse_mcorpus_line(mcorpus_line)
    return any(p.low and p.nucleus == 1 for p in phrases)


def split_records(recs: list[dict], n_dev: int, seed: int) -> tuple[list[dict], list[dict]]:
    idx = list(range(len(recs)))
    random.Random(seed).shuffle(idx)
    dev_idx = set(idx[:n_dev])
    train = [r for i, r in enumerate(recs) if i not in dev_idx]
    dev = [r for i, r in enumerate(recs) if i in dev_idx]
    return train, dev


def write_mcorpus(recs: list[dict], path: str | Path) -> dict:
    data = "".join(r["mcorpus"].replace("\n", " ") + "\n" for r in recs).encode("utf-8")
    Path(path).write_bytes(data)
    return {"lines": len(recs), "sha256": hashlib.sha256(data).hexdigest()}


def _counts(recs: list[dict]) -> dict[str, int]:
    return dict(sorted(collections.Counter(r["source"] for r in recs).items()))


def assemble(inputs: list[Path], eval_jsonl: Path, out: Path,
             labeler: Callable[[list[str]], list[str]] | None = None, *,
             n_dev: int = 1000, n_step2: int = 10000, seed: int = 20261216) -> dict:
    recs: list[dict] = []
    for p in inputs:
        for rec, where in _read_records(Path(p)):
            src = _check(rec, where)
            if src not in E2_SOURCES:
                raise ValueError(f"{where}: source {src!r} は E2 では使わない（jmd は非商用のため除外）")
            recs.append(rec)
    eval_texts = [json.loads(ln)["text"] for ln in Path(eval_jsonl).read_text(encoding="utf-8").splitlines()
                  if ln.strip()]
    grams = ngram_set(eval_texts)
    dropped: dict[str, collections.Counter] = {k: collections.Counter()
                                               for k in ("eval_overlap", "duplicate", "l1_label")}
    seen: set[str] = set()
    kept = []
    for r in recs:
        t = r["text"].strip()
        if eval_overlap(t, grams):
            dropped["eval_overlap"][r["source"]] += 1
        elif t in seen:
            dropped["duplicate"][r["source"]] += 1
        else:
            seen.add(t)
            kept.append(r)

    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td) / "filtered.jsonl"
        tmp.write_text("".join(json.dumps(r, ensure_ascii=False) + "\n" for r in kept), encoding="utf-8")
        base = build_training_set([tmp], out, labeler)
    labeled = [json.loads(ln) for ln in (out / "train.jsonl").read_text(encoding="utf-8").splitlines() if ln]
    final = []
    for r in labeled:
        if has_l1(r["mcorpus"]):
            dropped["l1_label"][r["source"]] += 1
        else:
            final.append(r)

    train, dev = split_records(final, n_dev, seed)
    step2 = [train[i] for i in sorted(random.Random(seed + 1).sample(range(len(train)), min(n_step2, len(train))))]
    files = {name: write_mcorpus(rs, out / name)
             for name, rs in (("train.mcorpus", train), ("dev.mcorpus", dev), ("train_step2.mcorpus", step2))}
    man = {
        "counts": _counts(final),
        "total": len(final),
        "claude_records": base.claude_records,
        "licenses": base.licenses,
        "dropped": {k: dict(sorted(v.items())) for k, v in dropped.items()},
        "splits": {"train": _counts(train), "dev": _counts(dev), "train_step2": _counts(step2)},
        "files": files,
        "seed": seed,
        "eval_overlap_chars": OVERLAP_CHARS,
        "n_eval_sentences": len(eval_texts),
    }
    (out / "e2_manifest.json").write_text(json.dumps(man, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    return man


# ---------------------------------------------------------------- CLI
def _read_goshu(paths: list[str]) -> dict:
    g: dict = {}
    for p in paths:
        for ln in open(p, encoding="utf-8"):
            sf, rd, v = ln.rstrip("\n").split("\t")
            g[(sf, rd)] = v
    return g


def main(argv: list[str] | None = None) -> None:
    import argparse
    import os
    import re

    from .evaluate import DEFAULT_DATA_DIR, default_model, read_split
    from .rules import read_rules_tsv
    from .silver import build_goshu_table, load_lexicon, run_silver

    ap = argparse.ArgumentParser(description="E2 の学習データ（銀コーパス + 生成文 + CPJD 大阪話者）を組み立てる")
    ap.add_argument("--input", action="append", required=True, help=".jsonl（source 必須）か cpjd*/wikipedia*.txt")
    ap.add_argument("--cpjd-transcript", help="CPJD の大阪話者の transcript.txt（NNN: 文）。cpjd_osaka.txt に直して加える")
    ap.add_argument("--eval-jsonl", default=os.path.join(DEFAULT_DATA_DIR, "eval", "claude_eval_sentences.jsonl"))
    ap.add_argument("--dic", default="/root/keihan-work/dic_keihan.ltsv", help="B3 の注釈付き辞書（label_sentence 用）")
    ap.add_argument("--goshu", action="append", default=[], help="表層<TAB>読み<TAB>語種 の TSV（複数可）")
    ap.add_argument("--build-goshu", help="付与が要る文の漢字 2 字の語種表をここに書いて加える（MeCab と unidic-lite が要る）")
    ap.add_argument("--data-dir", default=DEFAULT_DATA_DIR)
    ap.add_argument("--out", required=True, help="出力ディレクトリ（リポジトリの外）")
    ap.add_argument("--n-dev", type=int, default=1000)
    ap.add_argument("--n-step2", type=int, default=10000)
    ap.add_argument("--seed", type=int, default=20261216)
    ap.add_argument("--workers", type=int, default=8)
    ap.add_argument("--converter", help="東京式 -> 京阪式の変換器の重み（E2b）。無ければ B2 の規則表")
    a = ap.parse_args(argv)
    try:
        default_model()  # 1 段目の公開モデル（KEIHAN_PUBLIC_MODEL）
    except RuntimeError as e:
        ap.error(str(e))
    inputs = [Path(p) for p in a.input]
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    if a.cpjd_transcript:
        cp = out / "cpjd_osaka.txt"
        cp.write_text("".join(s + "\n" for s in load_cpjd_osaka(a.cpjd_transcript)), encoding="utf-8")
        inputs.append(cp)
    goshu = _read_goshu(a.goshu)
    if a.build_goshu:
        import unidic_lite

        todo = [r["text"] for p in inputs for r, _ in _read_records(p) if not r.get("mcorpus")]
        cands = sorted({run[i:i + 2] for t in todo for run in re.findall(r"[一-鿿々]{2,}", t)
                        for i in range(len(run) - 1)})
        extra = build_goshu_table(cands, unidic_lite.DICDIR)
        with open(a.build_goshu, "w", encoding="utf-8") as f:
            for (k, r), v in sorted(extra.items()):
                f.write(f"{k}\t{r}\t{v}\n")
        print(f"goshu: {len(cands)} candidates, {len(extra)} entries -> {a.build_goshu}")
        goshu.update(extra)
    rules = read_rules_tsv(os.path.join(a.data_dir, "rules", "tokyo_to_keihan.tsv"))
    split = read_split(os.path.join(a.data_dir, "wiktionary", "split.tsv"))
    lex = load_lexicon(a.dic, {r for r, s in split.items() if s == "heldout"})
    os.environ.setdefault("OMP_NUM_THREADS", "1")
    conv = None
    if a.converter:
        from .converter import Converter

        conv = Converter.load(a.converter)
    man = assemble(inputs, Path(a.eval_jsonl), out,
                   labeler=lambda texts: run_silver(texts, lex, rules, a.workers, goshu=goshu or None, converter=conv),
                   n_dev=a.n_dev, n_step2=a.n_step2, seed=a.seed)
    if a.converter:  # どの付与器で付けたかを manifest に残す
        import hashlib

        man["labeler"] = {"kind": "converter", "converter_sha256": hashlib.sha256(Path(a.converter).read_bytes()).hexdigest()}
    else:
        man["labeler"] = {"kind": "rules"}
    (out / "e2_manifest.json").write_text(json.dumps(man, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: man[k] for k in ("counts", "total", "claude_records", "dropped", "splits")},
                     ensure_ascii=False))


if __name__ == "__main__":
    main()
