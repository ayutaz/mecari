# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
# Copied unchanged (apart from the license header above and this note) from mecari-eval research_notes/Mecari 特化学習の優位性/work/scratch_training/scripts/extract_wiki_sentences.py
# (same project owner). Input: wikimedia/wikipedia 20231101.ja parquet (CC BY-SA 4.0).
"""Extract clean Japanese sentences from one wikimedia/wikipedia 20231101.ja parquet shard.

usage: python -I extract_wiki_sentences.py <shard.parquet> <eval_dir> <out.txt> [max_sentences]
- Splits paragraphs on 。, keeps sentences of 12-80 chars that end with 。, contain kana,
  have no markup/odd brackets, and are not exact (normalized) matches of any eval text.
- Shuffles globally (seed 20261215) and writes up to max_sentences unique sentences.
"""
import json, random, re, sys, unicodedata
from pathlib import Path
import pyarrow.parquet as pq

shard, eval_dir, out = sys.argv[1], Path(sys.argv[2]), sys.argv[3]
max_n = int(sys.argv[4]) if len(sys.argv) > 4 else 400000

def key(s):
    s = unicodedata.normalize("NFKC", s)
    return re.sub(r"[\s。、，．,.・「」『』（）()！？!?]", "", s)

eval_keys = set()
for f in ["yomi300.jsonl", "fresh_test99.jsonl", "jsut5000.jsonl"]:
    for l in (eval_dir / f).read_text(encoding="utf-8").splitlines():
        if l.strip():
            eval_keys.add(key(json.loads(l)["text"]))

KANA = re.compile(r"[ぁ-ゖ]")
BAD = re.compile(r"[\[\]{}<>|=*#\\/@^~_\t]|https?:|\.\.\.|…|[\u0000-\u001f]")
seen, sents, n_eval_dup, n_articles = set(), [], 0, 0
pf = pq.ParquetFile(shard)
for batch in pf.iter_batches(columns=["text"], batch_size=2000):
    for text in batch.column(0).to_pylist():
        n_articles += 1
        for para in text.split("\n"):
            para = para.strip()
            if "。" not in para:
                continue
            for s in re.findall(r"[^。]+。", para):
                s = s.strip()
                if not (12 <= len(s) <= 80) or not KANA.search(s) or BAD.search(s):
                    continue
                if s.count("「") != s.count("」") or s.count("（") != s.count("）") or s.count("(") != s.count(")"):
                    continue
                if s[0] in "、，）)」』・":
                    continue
                k = key(s)
                if k in eval_keys:
                    n_eval_dup += 1
                    continue
                if k in seen:
                    continue
                seen.add(k)
                sents.append(s)
random.Random(20261215).shuffle(sents)
Path(out).write_text("\n".join(sents[:max_n]) + "\n", encoding="utf-8")
print(json.dumps({"articles": n_articles, "unique_sentences": len(sents), "written": min(max_n, len(sents)),
                  "dropped_eval_exact_matches": n_eval_dup}, ensure_ascii=False))
