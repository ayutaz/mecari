#!/usr/bin/env bash
# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
# Usage: compat_check.sh <ref_bin_dir> <new_bin_dir> <model> <out_dir> [data_dir]
#   data_dir: jsut5000.jsonl / yomi300.jsonl / fresh_test99.jsonl のあるディレクトリ。
#             第 5 引数か環境変数 KEIHAN_EVAL_DATA のどちらかで必ず与える（既定値なし）。
# 3 つの評価セットを両バイナリで解析し、ltsv / mcorpus 出力が byte 一致か比べる。差分があれば rc=1。
set -euo pipefail
ref_dir=$(realpath "${1:?ref_bin_dir}"); new_dir=$(realpath "${2:?new_bin_dir}")
model=$(realpath "${3:?model}"); out=${4:?out_dir}
mkdir -p "$out"; out=$(realpath "$out")
D=${5:-${KEIHAN_EVAL_DATA:-}}
[ -n "$D" ] || { echo "compat_check.sh: 評価データの dir を第 5 引数か KEIHAN_EVAL_DATA で与える" >&2; exit 2; }
declare -A SRC=([jsut5000]=jsut5000 [yomi300]=yomi300 [fresh99]=fresh_test99)

run() { # <bin_dir> <tag> <set> <fmt>
  RUNFILES_DIR="$1/mecari_analyze_main.runfiles" "$1/mecari_analyze_main" \
    --model="$model" --input="$out/$3.txt" --output_format="$4" \
    --output="$out/$2/$3.$4" 2>"$out/$2/$3.$4.err"
}
total=0
for set in jsut5000 yomi300 fresh99; do
  python3 -c "import sys,json
for l in open(sys.argv[1],encoding=\"utf-8\"):
    l=l.strip()
    if l: print(json.loads(l)[\"text\"].replace(\"\n\",\" \"))" "$D/${SRC[$set]}.jsonl" > "$out/$set.txt"
  n=0
  for fmt in ltsv mcorpus; do
    mkdir -p "$out/ref" "$out/new"
    run "$ref_dir" ref "$set" "$fmt"; run "$new_dir" new "$set" "$fmt"
    cmp -s "$out/ref/$set.$fmt" "$out/new/$set.$fmt" || n=$((n+1))
  done
  echo "$set: $(wc -l < "$out/$set.txt") 文, 差分 $n 件 (ltsv+mcorpus)"
  total=$((total+n))
done
echo "total_diffs=$total"
[ "$total" -eq 0 ]
