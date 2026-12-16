# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""確認ページ用の review_items.jsonl を作る。kind ごとの件数上限（予算）を強制する。"""
from __future__ import annotations

import json
import random
from pathlib import Path

# ユーザー本人の確認予算（合計 300 件）
BUDGETS = {
    "model_compare": 30,
    "rule": 10,
    "word": 100,
    "train_spot": 30,
    "eval_sentence": 100,
    "wikt_spot": 30,
}


def make_items(kind, entries, seed=0, key_out=None):
    """entries から kind の上限件数までの確認項目を作る。

    entries の各要素: text, moras（必須）, candidates=[{generator, pitch}], meta(任意)。
    各 pitch の長さは moras の長さと一致しなければならない（違えば ValueError）。
    model_compare は候補順をシャッフルし、生成元名は項目に入れない。
    生成元の対応は key_out（dict）に id -> {label: generator} で書き出す（model_compare では必須）。
    key_out は write_key で、ブラウザが読まない場所へ保存すること。
    """
    if kind not in BUDGETS:
        raise ValueError(f"unknown kind: {kind}")
    if kind == "model_compare" and key_out is None:
        raise ValueError("model_compare では key_out（生成元の対応表）が必須です。write_key で保存してください")
    rng = random.Random(f"{kind}:{seed}")
    items = []
    for n, e in enumerate(list(entries)[: BUDGETS[kind]], 1):
        iid = f"{kind}-{n:04d}"
        moras = e.get("moras")
        if not moras:
            raise ValueError(f"{iid}: moras が必須です")
        cands = list(e.get("candidates", []))
        for c in cands:
            if len(c["pitch"]) != len(moras):
                raise ValueError(f"{iid}: moras({len(moras)}) と pitch({len(c['pitch'])}) の長さが違います")
        if kind == "model_compare":
            rng.shuffle(cands)
        meta = {k: v for k, v in (e.get("meta") or {}).items() if k != "generator"}
        meta["moras"] = list(moras)
        out, key = [], {}
        for j, c in enumerate(cands):
            label = chr(ord("A") + j)
            out.append({"label": label, "pitch": c["pitch"]})
            key[label] = c.get("generator")
        if key_out is not None:
            key_out[iid] = key
        items.append({"id": iid, "kind": kind, "text": e["text"], "candidates": out, "meta": meta})
    return items


def write_jsonl(path, items):
    with open(path, "w", encoding="utf-8") as f:
        for it in items:
            f.write(json.dumps(it, ensure_ascii=False) + "\n")


def write_key(path, key, review_dir=None):
    """生成元の対応表を保存する。review_dir（ブラウザが読む場所）の中には書けない。"""
    path = Path(path).resolve()
    if review_dir is not None:
        rd = Path(review_dir).resolve()
        if path == rd or rd in path.parents:
            raise ValueError("対応表をブラウザが読むディレクトリに置いてはいけません")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(key, ensure_ascii=False, indent=1), encoding="utf-8")
