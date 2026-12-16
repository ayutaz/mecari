#!/usr/bin/env bash
# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
# Usage: tools/keihan/bazel.sh <build|test> [--wasm] <targets...>   (bazel の終了コードを返す)
#   --wasm: WASM（emscripten）のターゲット用。libc++ などのフラグを host（ビルド用の道具）にだけ付ける
#           （target 側にも付けると emcc が -stdlib=libc++ を未使用の引数として拒む）
# WSL の開発環境のための補助スクリプト。環境変数:
#   MECARI_BUILD_ROOT  clang・libc++（llvm/）と bazelisk など（tools/）を置いたディレクトリ（既定値は下の B の行）
#   BAZEL_DISK_CACHE   bazel の --disk_cache（既定 $HOME/.cache/bazel-disk）
#   JOBS               --jobs（最大 12）
set -euo pipefail
cmd=${1:?usage: bazel.sh <build|test> [--wasm] <targets...>}
shift
wasm=0
if [ "${1:-}" = --wasm ]; then wasm=1; shift; fi
case "$cmd" in build|test) ;; *) echo "bazel.sh: build か test を指定: $cmd" >&2; exit 2;; esac

B=${MECARI_BUILD_ROOT:-/root/mecari-build}
export PATH=$B/tools:$B/llvm/bin:/usr/local/bin:/usr/bin:/bin
export USE_BAZEL_VERSION=9.x
export CC=$B/llvm/bin/clang CXX=$B/llvm/bin/clang++
cd "$(git rev-parse --show-toplevel)"

L=$B/llvm/lib/x86_64-unknown-linux-gnu
LIBCXX=(--host_cxxopt=-stdlib=libc++ --host_linkopt=-stdlib=libc++
  --host_linkopt=-fuse-ld=lld --host_linkopt=-Wl,-rpath,$L --host_linkopt=-lm
  --host_linkopt=-Wl,--disable-new-dtags)
[ "$wasm" = 1 ] || LIBCXX+=(--cxxopt=-stdlib=libc++ --linkopt=-stdlib=libc++
  --linkopt=-fuse-ld=lld --linkopt=-Wl,-rpath,$L --linkopt=-lm
  --linkopt=-Wl,--disable-new-dtags)
extra=()
[ "$cmd" = test ] && extra+=(--test_output=errors)

# ローカル負荷の規則: ビルドは同時に 1 本だけ、--jobs は最大 12
jobs=${JOBS:-12}
[ "$jobs" -gt 12 ] && jobs=12
exec 9>/tmp/keihan-bazel.lock
if ! flock -n 9; then
  echo "bazel.sh: 他の bazel ビルドが実行中。ロック待ち (/tmp/keihan-bazel.lock)..." >&2
  flock 9
fi

t0=$(date +%s)
set +e
# bazel のサーバー（常駐）にロックの fd 9 を継承させない（継承するとビルド後もロックが解放されない）
bazel "$cmd" --config=opt --repo_env=CC=$CC --repo_env=CXX=$CXX --action_env=CC=$CC \
  --disk_cache="${BAZEL_DISK_CACHE:-$HOME/.cache/bazel-disk}" "${LIBCXX[@]}" --jobs="$jobs" "${extra[@]}" "$@" 9>&-
rc=$?
set -e
echo "rc=$rc ${cmd}_sec=$(( $(date +%s)-t0 ))"
exit $rc
