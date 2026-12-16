#!/usr/bin/env bash
# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
# Usage: tools/keihan/toy_keihan.sh [out_dir] [toy_dir]
#   toy_dir は引数か環境変数 KEIHAN_TOY_DIR のどちらかで必ず与える。
#
# 京阪式のトイ学習（設計メモ §4 の試作の再現）。手元で動かしてよい唯一の学習で、数十文規模。
#   1. 学習・解析・評価・モデル確認のバイナリを tools/keihan/bazel.sh でビルドする
#   2. トイデータ（読み取りのみ。out_dir に複製して使う）を --ja_accent_system=keihan で学習する
#   3. 書き出したモデルから accent_system を読み戻し、keihan であることを確かめる
#   4. held-out をプレーンテキストから解析し、正解の mcorpus と行単位で比べる
#   5. mecari_evaluate_main で held-out を評価する
# 合格条件（満たさなければ rc=1）:
#   - accent_system=keihan が読み戻せる
#   - held-out の完全一致が 6 文中 4 文以上
#   - 予測に ^L が出る
#   - 予測（held-out と、下の確認文）に いん!ど（特殊拍 ん の核）が 1 つ以上出る
# インド(^いん!ど) の行全体が正解と一致するかは表示するだけで、判定には使わない。
# 17 文のトイでは「インドで読む」の文脈だけ ^い!んど に揺れるので、確認文
# 「インドに行く。」「インドで。」も解析して いん!ど を探す。
# トイデータは試作で Wiktionary 由来の例から作ったもの。ライセンスを確かめていないので
# リポジトリには入れず、toy_dir としてリポジトリの外を参照する。
set -euo pipefail
ROOT=$(git rev-parse --show-toplevel)
OUT=${1:-/root/keihan-work/toy-keihan}
TOY=${2:-${KEIHAN_TOY_DIR:-}}
[ -n "$TOY" ] || { echo "toy_keihan.sh: toy_dir を第 2 引数か KEIHAN_TOY_DIR で与える" >&2; exit 2; }
for f in dic.ltsv train.mcorpus test.mcorpus heldout.mcorpus; do
  [ -f "$TOY/$f" ] || { echo "toy_keihan.sh: $TOY/$f がない" >&2; exit 2; }
done

cd "$ROOT"
tools/keihan/bazel.sh build //mecari:mecari_train_main //mecari:mecari_analyze_main \
  //mecari:mecari_evaluate_main //mecari:mecari_model_accent_system_main \
  //mecari/testing:test_suffix_word_verbalizer_data.bin \
  //mecari/semiotic/japanese_monetary_data:japanese_monetary_data.bin \
  //mecari/semiotic/time_zone_data:time_zone_data_ja_jp.bin
BIN=$ROOT/bazel-bin/mecari
RES=(--japanese_suffix_word_verbalizer_data_path="$BIN/testing/test_suffix_word_verbalizer_data.bin"
  --japanese_monetary_data_path="$BIN/semiotic/japanese_monetary_data/japanese_monetary_data.bin"
  --japanese_time_zone_data_path="$BIN/semiotic/time_zone_data/time_zone_data_ja_jp.bin")
run() {  # <binary name> <args...>
  local b=$1; shift
  RUNFILES_DIR="$BIN/$b.runfiles" "$BIN/$b" "$@"
}

rm -rf "$OUT"; mkdir -p "$OUT/model"
cp "$TOY"/{dic.ltsv,train.mcorpus,test.mcorpus,heldout.mcorpus} "$OUT/"

echo "== 学習 (--ja_accent_system=keihan)"
run mecari_train_main --stderrthreshold=0 --ja_accent_system=keihan \
  --dictionary="$OUT/dic.ltsv" --training_data="$OUT/train.mcorpus" \
  --test_data="$OUT/test.mcorpus" --model_prefix="$OUT/model/keihan" \
  --ja_feature_extractor_config_path="$ROOT/mecari/japanese_feature_extractor_config.textproto" \
  "${RES[@]}" --ja_accent_optimizer_arow_fobos_r=1.0 \
  --ja_accent_optimizer_arow_fobos_c=0.01 --lattice_builder_threads=4 \
  > "$OUT/train.log" 2>&1 || { tail -20 "$OUT/train.log"; echo "NG: 学習が失敗"; exit 1; }
grep -E "epoch=|non-zero weights" "$OUT/train.log" | tail -8 || true

fail=0
echo "== モデルの accent_system（読み戻し）"
system=$(run mecari_model_accent_system_main --model="$OUT/model/keihan.model") || true
echo "$system"
[ "$system" = "accent_system=keihan (1)" ] || { echo "NG: accent_system が keihan でない"; fail=1; }

echo "== held-out の予測（プレーンテキスト → mcorpus）"
sed -E 's/\([^)]*\)//g; s/\{[^}]*\}//g' "$OUT/heldout.mcorpus" > "$OUT/heldout.txt"
run mecari_analyze_main --model="$OUT/model/keihan.model" --input="$OUT/heldout.txt" \
  --input_format=plain --output_format=mcorpus --output="$OUT/heldout_pred.mcorpus" \
  2> "$OUT/analyze.log"
exact=0; total=0
while IFS=$'\t' read -r gold pred; do
  total=$((total + 1))
  if [ "$gold" = "$pred" ]; then exact=$((exact + 1)); mark=OK; else mark=NG; fi
  printf '%s gold: %s\n   pred: %s\n' "$mark" "$gold" "$pred"
done < <(paste "$OUT/heldout.mcorpus" "$OUT/heldout_pred.mcorpus")
echo "held-out 完全一致: $exact/$total"
[ "$total" -eq 6 ] && [ "$exact" -ge 4 ] || { echo "NG: 完全一致が 4/6 未満"; fail=1; }
grep -q '(^L' "$OUT/heldout_pred.mcorpus" || { echo "NG: 予測に ^L が出ない"; fail=1; }
printf '%s\n' 'インドに行く。' 'インドで。' > "$OUT/probe.txt"
run mecari_analyze_main --model="$OUT/model/keihan.model" --input="$OUT/probe.txt" \
  --input_format=plain --output_format=mcorpus --output="$OUT/probe_pred.mcorpus" \
  2>> "$OUT/analyze.log" || true
echo "確認文の予測:"; cat "$OUT/probe_pred.mcorpus" 2>/dev/null || true
cat "$OUT/heldout_pred.mcorpus" "$OUT/probe_pred.mcorpus" 2>/dev/null \
  | grep -qF 'いん!ど' || { echo "NG: 予測に いん!ど が出ない"; fail=1; }
# インドの行全体の一致は参考表示（判定には使わない）。
gold_india=$(grep 'インド(' "$OUT/heldout.mcorpus" || true)
if [ -n "$gold_india" ] && grep -qxF "$gold_india" "$OUT/heldout_pred.mcorpus"; then
  echo "参考: インドの行は正解と一致"
else
  echo "参考: インドの行は正解と一致しない（判定には使わない）"
fi

echo "== held-out の評価（mecari_evaluate_main）"
run mecari_analyze_main --model="$OUT/model/keihan.model" --input="$OUT/heldout.mcorpus" \
  --input_format=corpus --output_format=ltsv --output="$OUT/heldout_pred.ltsv" \
  2>> "$OUT/analyze.log"
run mecari_evaluate_main --oracle="$OUT/heldout.mcorpus" \
  --predicted="$OUT/heldout_pred.ltsv" --diffs_path="$OUT/heldout.diff" \
  > "$OUT/eval.tsv" 2> "$OUT/eval.log"
grep -E "^/segmentation_pron(_accent)?/exact" "$OUT/eval.tsv" || true

[ "$fail" -eq 0 ] && echo "toy_keihan: PASS" || echo "toy_keihan: FAIL"
exit "$fail"
