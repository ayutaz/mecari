#!/usr/bin/env bash
# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
# WSL の開発用の補助: 現在のクローンの現在のブランチを origin へプッシュする（WSL の git には GitHub 資格情報が無いため
# Windows の git.exe を使う）。WSL 以外では普通の git push を使う。
set -euo pipefail
git.exe -c safe.directory="*" -C "$(wslpath -w "$(git rev-parse --show-toplevel)")" push -u origin "$(git rev-parse --abbrev-ref HEAD)"
