# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""vast の API キーと Codex の一時ディレクトリに、個人の環境のパスを既定値として持たない。

- vast: 引数 api_key、環境変数 VAST_API_KEY、KEIHAN_DOTENV（.env のパス）の順。どれも無ければ分かる RuntimeError。
- codex: 引数 win_tmp か環境変数 KEIHAN_WIN_TMP。無ければ Codex を呼ぶ前に RuntimeError。
- 台帳: 環境変数 KEIHAN_VAST_LEDGER で差し替えられる。
"""
import os
import subprocess
import sys
from pathlib import Path

import pytest

from keihan_tools import vast
from keihan_tools.gen import codex_runner

SRC = Path(vast.__file__).resolve().parent


@pytest.fixture
def no_key_env(monkeypatch):
    monkeypatch.delenv("VAST_API_KEY", raising=False)
    monkeypatch.delenv("KEIHAN_DOTENV", raising=False)


def test_sources_have_no_personal_paths():
    # 探す文字列は分けて書く（このファイル自体がリポジトリ全体の grep に当たらないように）
    bad = ("/mnt/c/" + "Users", "C:\\" + "Users")
    for p in [SRC / "vast.py", *sorted((SRC / "gen").glob("*.py"))]:
        text = p.read_text(encoding="utf-8")
        assert not any(b in text for b in bad), p
    assert not hasattr(vast, "DEFAULT_DOTENV")


def test_client_without_any_key_source_fails_clearly(no_key_env):
    with pytest.raises(RuntimeError) as e:
        vast.VastClient()
    assert "VAST_API_KEY" in str(e.value) and "KEIHAN_DOTENV" in str(e.value)


def test_client_reads_key_from_environment(no_key_env, monkeypatch):
    monkeypatch.setenv("VAST_API_KEY", "from-env")
    assert vast.VastClient()._key == "from-env"


def test_client_reads_key_from_dotenv_path(no_key_env, monkeypatch, tmp_path):
    env = tmp_path / "x.env"
    env.write_text("VAST_API_KEY=from-file\n", encoding="utf-8")
    monkeypatch.setenv("KEIHAN_DOTENV", str(env))
    assert vast.VastClient()._key == "from-file"


def test_client_dotenv_path_missing_or_without_key_fails_clearly(no_key_env, monkeypatch, tmp_path):
    monkeypatch.setenv("KEIHAN_DOTENV", str(tmp_path / "missing.env"))
    with pytest.raises(RuntimeError, match="missing.env"):
        vast.VastClient()
    env = tmp_path / "empty.env"
    env.write_text("OTHER=1\n", encoding="utf-8")
    monkeypatch.setenv("KEIHAN_DOTENV", str(env))
    with pytest.raises(RuntimeError, match="VAST_API_KEY"):
        vast.VastClient()


def test_explicit_key_wins(no_key_env):
    assert vast.VastClient(api_key="k")._key == "k"


def test_ledger_path_can_be_overridden_by_environment(tmp_path):
    led = tmp_path / "led.jsonl"
    env = dict(os.environ, KEIHAN_VAST_LEDGER=str(led))
    out = subprocess.run([sys.executable, "-c", "from keihan_tools import vast; print(vast.LEDGER)"],
                         env=env, capture_output=True, text=True, check=True).stdout.strip()
    assert out == str(led)


def test_codex_without_win_tmp_fails_before_calling_codex(monkeypatch):
    monkeypatch.delenv("KEIHAN_WIN_TMP", raising=False)
    calls = []
    with pytest.raises(RuntimeError, match="KEIHAN_WIN_TMP"):
        codex_runner.run_codex("x", run=lambda *a, **k: calls.append(a))
    assert calls == []


def test_codex_uses_win_tmp_from_argument_or_environment(monkeypatch, tmp_path):
    monkeypatch.setattr(codex_runner, "_winpath", lambda p: str(p))

    def fake_run(cmd, **kw):
        out = Path(cmd[cmd.index("-o") + 1])
        assert out.parent.parent == expect
        out.write_text("ok", encoding="utf-8")

    monkeypatch.delenv("KEIHAN_WIN_TMP", raising=False)
    expect = tmp_path / "arg"
    expect.mkdir()
    assert codex_runner.run_codex("x", run=fake_run, win_tmp=str(expect)) == "ok"
    expect = tmp_path / "env"
    expect.mkdir()
    monkeypatch.setenv("KEIHAN_WIN_TMP", str(expect))
    assert codex_runner.run_codex("x", run=fake_run) == "ok"
