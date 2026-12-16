# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""開発用のスクリプト（tools/keihan/*.sh）は、ビルド環境の場所を環境変数で差し替えられる（M11）。
エージェントの環境のファイル（.claude/）はリポジトリに入れない。"""
import re
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[4]
SCRIPTS = ["tools/keihan/bazel.sh", "tools/keihan/train_keihan.sh", "tools/keihan/push.sh"]


@pytest.mark.parametrize("name", SCRIPTS)
def test_build_root_is_only_a_default_of_an_environment_variable(name):
    text = (ROOT / name).read_text(encoding="utf-8")
    # 固定の /root/mecari-build は ${MECARI_BUILD_ROOT:-/root/mecari-build} の既定値としてだけ書く
    rest = text.replace("${MECARI_BUILD_ROOT:-/root/mecari-build}", "")
    assert "/root/mecari-build" not in rest
    # 探す文字列は分けて書く（このファイル自体がリポジトリ全体の grep に当たらないように）
    assert not re.search("/" + "home/|/mnt/c/|C:" + r"\\\\", text)


def test_bazel_sh_uses_the_build_root_override():
    text = (ROOT / "tools/keihan/bazel.sh").read_text(encoding="utf-8")
    assert "MECARI_BUILD_ROOT" in text


def test_readme_calls_push_sh_a_wsl_development_helper():
    text = (ROOT / "tools/keihan/py/README.md").read_text(encoding="utf-8")
    assert "push.sh" in text and "WSL" in text and "MECARI_BUILD_ROOT" in text


def test_no_agent_environment_files_are_tracked():
    try:
        out = subprocess.run(["git", "-C", str(ROOT), "ls-files", ".claude"], check=True, capture_output=True,
                             text=True).stdout
    except (OSError, subprocess.CalledProcessError):
        pytest.skip("git が使えない")
    assert out.strip() == ""
