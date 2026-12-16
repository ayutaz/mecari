# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""Codex CLI（Windows のみ導入）を WSL から Windows 相互運用で呼ぶ。

実コマンド: cmd.exe /c codex exec --skip-git-repo-check --ephemeral -s read-only -o <win path> -
プロンプトは cmd.exe のクォート問題を避けるため標準入力（`-`）で渡す。
"""
from __future__ import annotations

import os
import subprocess
import tempfile
from pathlib import Path

from .prompts import Prompt, build, parse_lines
from .store import GenRecord, now_iso


# UNC(wsl.localhost) パスだと codex が失敗するため、Windows 側ドライブの一時領域に出力させる。
# その場所（WSL から見たパス）は引数 win_tmp か環境変数 KEIHAN_WIN_TMP で与える（既定値は持たない）。
WIN_TMP_ENV = "KEIHAN_WIN_TMP"


def _winpath(p: Path) -> str:
    return subprocess.run(["wslpath", "-w", str(p)], capture_output=True, text=True, check=True).stdout.strip()


def _win_tmp(win_tmp: str | None) -> str:
    d = win_tmp or os.environ.get(WIN_TMP_ENV)
    if not d:
        raise RuntimeError(
            f"set {WIN_TMP_ENV} (or pass win_tmp=) to a temporary directory on a Windows drive, as seen from WSL "
            f"(for example /mnt/c/tmp): codex fails to write its output to a \\\\wsl.localhost path"
        )
    if not Path(d).is_dir():
        raise RuntimeError(f"{WIN_TMP_ENV} / win_tmp is not a directory: {d}")
    return d


def run_codex(text: str, *, timeout: int = 600, run=subprocess.run, win_tmp: str | None = None) -> str:
    with tempfile.TemporaryDirectory(dir=_win_tmp(win_tmp)) as d:
        out = Path(d) / "last.txt"
        cmd = [
            "cmd.exe", "/c", "codex", "exec", "--skip-git-repo-check", "--ephemeral",
            "-s", "read-only", "-o", _winpath(out), "-",
        ]
        run(cmd, input=text.encode("utf-8"), capture_output=True, check=True, timeout=timeout)
        return out.read_text(encoding="utf-8")


def generate_codex(prompt: Prompt, n: int, *, run_fn=run_codex) -> list[GenRecord]:
    lines = parse_lines(run_fn(build(prompt, n)), n)
    ts = now_iso()
    return [GenRecord(ln, "codex", "codex", prompt.id, ts) for ln in lines]
