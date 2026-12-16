#!/usr/bin/env bash
# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
# Usage: tools/keihan/train_keihan.sh <out_dir> <configs.json> <data_file>... [-- <train_remote の追加引数>]
#
# 京阪モデル（2 段構成の 2 段目、--ja_accent_system=keihan）を vast.ai のインスタンスで学習する。
# 手元ではビルドと荷造りだけを行い、学習はしない（GPU も使わない。インスタンスの GPU も使わない）。
#   1. mecari_train_main を tools/keihan/bazel.sh でビルドし、libc++ の共有ライブラリ（rpath の先）と
#      libatomic、学習に使う資源ファイルと一緒に <out_dir>/bundle.tar.gz にまとめる（sha256 も記録）
#   2. <data_file>（学習・dev の mcorpus、辞書 LTSV、symbols.ltsv）を <out_dir>/data.tar.gz にまとめる
#   3. keihan_tools.train_remote が vast の session（keihan_tools.vast）でインスタンスを立て、
#      制御サーバ経由で送って configs.json の設定ごとに並列に学習し、out_<name>.tar.gz を受け取って破棄する
# configs.json: [{"name": "s3_r1_c001", "training_data": "train.mcorpus", "r": 1.0, "c": 0.01,
#                 "dictionary": "dic_keihan_keep.ltsv"}, ...]（TrainConfig のフィールド）
# 環境変数:
#   VAST_API_KEY か KEIHAN_DOTENV（VAST_API_KEY を書いた .env のパス）のどちらか（keihan_tools.vast が読む。既定値なし）
#   KEIHAN_VAST_LEDGER  vast の費用の台帳（JSON Lines）。既定 /root/keihan-work/vast_costs.jsonl
#   KEIHAN_RES_DIR   suffix_mozc.bin / japanese_monetary_data.bin / time_zone_data_ja_jp.bin /
#                    mecari_foreign_to_kana.bin のあるディレクトリ（既定値なし）
#   KEIHAN_LLVM_LIB  libc++ の共有ライブラリのディレクトリ（既定 $MECARI_BUILD_ROOT/llvm/lib/x86_64-unknown-linux-gnu）
#   MECARI_BUILD_ROOT  clang・libc++ を置いたディレクトリ（tools/keihan/bazel.sh と同じ。既定値は下の LLVM_LIB の行）
# Wikipedia の文を含むデータや学習済みモデルはリポジトリの外（out_dir）に置くこと。
set -euo pipefail
OUT=${1:?usage: train_keihan.sh <out_dir> <configs.json> <data_file>... [-- args]}
CONFIGS=${2:?configs.json}
shift 2
DATA=()
while [ $# -gt 0 ] && [ "$1" != "--" ]; do DATA+=("$1"); shift; done
[ "${1:-}" = "--" ] && shift
[ ${#DATA[@]} -gt 0 ] || { echo "train_keihan.sh: data_file を 1 つ以上与える" >&2; exit 2; }
: "${KEIHAN_RES_DIR:?KEIHAN_RES_DIR（学習の資源ファイルのディレクトリ）を与える}"
ROOT=$(git rev-parse --show-toplevel)
LLVM_LIB=${KEIHAN_LLVM_LIB:-${MECARI_BUILD_ROOT:-/root/mecari-build}/llvm/lib/x86_64-unknown-linux-gnu}  # bazel.sh の rpath と同じ

cd "$ROOT"
tools/keihan/bazel.sh build //mecari:mecari_train_main
BIN=$ROOT/bazel-bin/mecari
mkdir -p "$OUT"
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
mkdir -p "$STAGE/bundle/bin" "$STAGE/bundle/lib" "$STAGE/bundle/res" "$STAGE/data"
cp -L "$BIN/mecari_train_main" "$STAGE/bundle/bin/"
cp -rL "$BIN/mecari_train_main.runfiles" "$STAGE/bundle/bin/"
# runfiles の MANIFEST は手元のビルドキャッシュの絶対パスを指す。残すと runfiles ライブラリがそれを優先し、
# インスタンスでは ICU のデータ（icudt*.dat）が見つからず落ちる。消してディレクトリでの探索にする。
rm -f "$STAGE/bundle/bin/mecari_train_main.runfiles/MANIFEST"
cp -L "$LLVM_LIB"/libc++.so.1 "$LLVM_LIB"/libc++abi.so.1 "$LLVM_LIB"/libunwind.so.1 "$STAGE/bundle/lib/"
cp -L "$(ldconfig -p | awk '/libatomic.so.1 .*x86-64/ {print $NF; exit}')" "$STAGE/bundle/lib/"
cp mecari/japanese_feature_extractor_config.textproto "$STAGE/bundle/res/"
for f in suffix_mozc.bin japanese_monetary_data.bin time_zone_data_ja_jp.bin mecari_foreign_to_kana.bin; do
  cp -L "$KEIHAN_RES_DIR/$f" "$STAGE/bundle/res/"
done
chmod -R u+w "$STAGE/bundle"
(cd "$STAGE/bundle" && find . -type f ! -path './bin/mecari_train_main.runfiles/*' | sort | xargs sha256sum) \
  > "$OUT/bundle_files.sha256"
echo "source_commit $(git rev-parse HEAD)" >> "$OUT/bundle_files.sha256"
tar -czf "$OUT/bundle.tar.gz" -C "$STAGE/bundle" .
for f in "${DATA[@]}"; do cp -L "$f" "$STAGE/data/"; done
(cd "$STAGE/data" && sha256sum ./*) > "$OUT/data_files.sha256"
tar -czf "$OUT/data.tar.gz" -C "$STAGE/data" .
ls -la "$OUT/bundle.tar.gz" "$OUT/data.tar.gz"

# requests と python-dotenv は tools/keihan/py の依存として uv.lock で版を固定している（--locked: lock と食い違えば止まる）
uv run --locked --project tools/keihan/py \
  python -m keihan_tools.train_remote --bundle "$OUT/bundle.tar.gz" --data "$OUT/data.tar.gz" \
  --configs "$CONFIGS" --out "$OUT" "$@"
