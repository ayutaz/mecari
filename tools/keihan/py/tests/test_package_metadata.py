# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""パッケージの設定に `uv init` の雛形（keihan-tools = keihan_tools:main と Hello の表示）が残っていない。"""
import tomllib
from pathlib import Path

import keihan_tools

PY = Path(__file__).resolve().parents[1]


def test_no_uv_init_scaffold():
    proj = tomllib.loads((PY / "pyproject.toml").read_text(encoding="utf-8"))["project"]
    assert "keihan-tools" not in proj.get("scripts", {})
    assert "keihan_tools:main" not in proj.get("scripts", {}).values()
    assert not hasattr(keihan_tools, "main")
    assert "Hello from" not in Path(keihan_tools.__file__).read_text(encoding="utf-8")


def test_runtime_dependencies_for_vast_are_declared():
    deps = tomllib.loads((PY / "pyproject.toml").read_text(encoding="utf-8"))["project"]["dependencies"]
    assert any(d.startswith("requests") for d in deps) and any(d.startswith("python-dotenv") for d in deps)
