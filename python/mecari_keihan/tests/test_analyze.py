# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""`analyze` の引数・環境変数・エラー（本物のバイナリの代わりに偽の CLI を使うので、いつでも動く）。"""
import json
import os
import stat
import sys
from pathlib import Path

import pytest

from mecari_keihan import MecariKeihanError, analyze

CANNED = "surface:雨\tpron:^あ!め\tlow_onset:false\tpitch:HL\n\n"

# 引数・RUNFILES_DIR・標準入力を記録し、決まった LTSV を返す偽の mecari_analyze_main。
FAKE = """\
import json, os, sys, time
time.sleep(float(os.environ.get("FAKE_SLEEP", "0")))
record = os.environ["FAKE_RECORD"]
with open(record, "w", encoding="utf-8") as f:
    json.dump({"argv": sys.argv[1:], "runfiles": os.environ.get("RUNFILES_DIR"),
               "stdin": sys.stdin.buffer.read().decode("utf-8")}, f)
if os.environ.get("FAKE_FAIL"):
    sys.stderr.write("F1216 mecari_analyze_main.cc:1] Check failed: something broke\\n")
    sys.exit(134)
sys.stdout.buffer.write(os.environ.get("FAKE_OUTPUT", %r).encode("utf-8"))
""" % CANNED


@pytest.fixture
def fake(tmp_path, monkeypatch):
    """偽のバイナリ・モデル・2 段目のモデルを作り、環境変数を空にする。"""
    script = tmp_path / "fake_main.py"
    script.write_text(FAKE, encoding="utf-8")
    binary = tmp_path / "bin" / "mecari_analyze_main"
    binary.parent.mkdir()
    binary.write_text(f"#!/bin/sh\nexec {sys.executable} {script} \"$@\"\n", encoding="utf-8")
    binary.chmod(binary.stat().st_mode | stat.S_IXUSR)
    model = tmp_path / "public.bin"
    model.write_bytes(b"x")
    accent = tmp_path / "keihan.model"
    accent.write_bytes(b"x")
    record = tmp_path / "record.json"
    for var in ("MECARI_BIN", "KEIHAN_PUBLIC_MODEL", "KEIHAN_ACCENT_MODEL", "RUNFILES_DIR",
                "FAKE_FAIL", "FAKE_OUTPUT", "FAKE_SLEEP"):
        monkeypatch.delenv(var, raising=False)
    monkeypatch.setenv("FAKE_RECORD", str(record))

    class Fake:
        pass

    f = Fake()
    f.binary, f.model, f.accent, f.tmp = str(binary), str(model), str(accent), tmp_path
    f.record = lambda: json.loads(record.read_text(encoding="utf-8"))
    return f


@pytest.mark.skipif(os.name != "posix", reason="偽のバイナリは sh スクリプト")
class TestAnalyze:
    def test_converter_mode_command_line(self, fake):
        tokens = analyze("雨", binary=fake.binary, model=fake.model)
        assert tokens == [{"sentence": 0, "surface": "雨", "pron": "^あ!め", "low_onset": "false",
                           "pitch": "HL"}]
        argv = fake.record()["argv"]
        assert f"--model={fake.model}" in argv
        assert "--keihan_mode=converter" in argv
        assert "--input_format=plain" in argv and "--output_format=ltsv" in argv
        assert "--output_keihan_fields=true" in argv
        assert not any(a.startswith("--keihan_accent_model") for a in argv)

    def test_text_goes_to_stdin_one_sentence_per_line(self, fake):
        analyze("雨が降る。\r\n晴れ", binary=fake.binary, model=fake.model)
        assert fake.record()["stdin"] == "雨が降る。\n晴れ\n"

    def test_lines_split_only_on_newlines(self, fake):
        # str.splitlines() も切る \x0c・\x1c・\x85・U+2028・U+2029 は行の中に残す（CLI は \n で切る）。
        analyze("雨\x0c晴れ\x1c曇り\x85霧 雪 雷\r風", binary=fake.binary, model=fake.model)
        assert fake.record()["stdin"] == "雨\x0c晴れ\x1c曇り\x85霧 雪 雷\n風\n"

    def test_relative_binary_is_not_searched_in_path(self, fake, monkeypatch):
        # カレントディレクトリの相対パスは、PATH ではなくそのファイルを実行する。
        empty = fake.tmp / "empty-path"
        empty.mkdir()
        monkeypatch.chdir(fake.tmp / "bin")
        monkeypatch.setenv("PATH", f"{empty}{os.pathsep}/usr/bin{os.pathsep}/bin")
        Path("mecari_analyze_main.runfiles").mkdir()
        analyze("雨", binary="mecari_analyze_main", model=fake.model)
        assert fake.record()["runfiles"] == fake.binary + ".runfiles"

    def test_timeout_is_passed_and_wrapped(self, fake, monkeypatch):
        monkeypatch.setenv("FAKE_SLEEP", "5")
        with pytest.raises(MecariKeihanError, match="timed out after 0.5 s"):
            analyze("雨", binary=fake.binary, model=fake.model, timeout=0.5)

    def test_no_timeout_by_default(self, fake, monkeypatch):
        monkeypatch.setenv("FAKE_SLEEP", "0.2")
        assert len(analyze("雨", binary=fake.binary, model=fake.model)) == 1

    def test_empty_text_does_not_run_the_cli(self, fake):
        assert analyze("", binary=fake.binary, model=fake.model) == []
        assert analyze(" \n\n", binary=fake.binary, model=fake.model) == []
        assert not (fake.tmp / "record.json").exists()

    def test_paths_from_environment_variables(self, fake, monkeypatch):
        monkeypatch.setenv("MECARI_BIN", fake.binary)
        monkeypatch.setenv("KEIHAN_PUBLIC_MODEL", fake.model)
        analyze("雨")
        assert f"--model={fake.model}" in fake.record()["argv"]

    def test_arguments_take_precedence_over_environment(self, fake, monkeypatch):
        monkeypatch.setenv("MECARI_BIN", str(fake.tmp / "missing"))
        monkeypatch.setenv("KEIHAN_PUBLIC_MODEL", str(fake.tmp / "missing.bin"))
        analyze("雨", binary=fake.binary, model=fake.model)
        assert f"--model={fake.model}" in fake.record()["argv"]

    def test_runfiles_dir_next_to_the_binary(self, fake):
        runfiles = Path(fake.binary + ".runfiles")
        analyze("雨", binary=fake.binary, model=fake.model)
        assert fake.record()["runfiles"] is None
        runfiles.mkdir()
        analyze("雨", binary=fake.binary, model=fake.model)
        assert fake.record()["runfiles"] == str(runfiles)

    def test_existing_runfiles_dir_is_kept(self, fake, monkeypatch):
        Path(fake.binary + ".runfiles").mkdir()
        monkeypatch.setenv("RUNFILES_DIR", "/somewhere/else")
        analyze("雨", binary=fake.binary, model=fake.model)
        assert fake.record()["runfiles"] == "/somewhere/else"

    def test_rules_mode(self, fake):
        analyze("雨", mode="rules", binary=fake.binary, model=fake.model)
        assert "--keihan_mode=rules" in fake.record()["argv"]

    def test_two_stage_mode_passes_the_accent_model(self, fake):
        analyze("雨", mode="two_stage", binary=fake.binary, model=fake.model,
                accent_model=fake.accent)
        argv = fake.record()["argv"]
        assert "--keihan_mode=two_stage" in argv
        assert f"--keihan_accent_model={fake.accent}" in argv

    def test_two_stage_accent_model_from_environment(self, fake, monkeypatch):
        monkeypatch.setenv("KEIHAN_ACCENT_MODEL", fake.accent)
        analyze("雨", mode="two_stage", binary=fake.binary, model=fake.model)
        assert f"--keihan_accent_model={fake.accent}" in fake.record()["argv"]

    def test_accent_model_environment_is_ignored_outside_two_stage(self, fake, monkeypatch):
        monkeypatch.setenv("KEIHAN_ACCENT_MODEL", fake.accent)
        analyze("雨", binary=fake.binary, model=fake.model)
        assert not any(a.startswith("--keihan_accent_model") for a in fake.record()["argv"])

    def test_cli_failure_raises_with_stderr(self, fake, monkeypatch):
        monkeypatch.setenv("FAKE_FAIL", "1")
        with pytest.raises(MecariKeihanError, match="exit status 134") as e:
            analyze("雨", binary=fake.binary, model=fake.model)
        assert "something broke" in str(e.value)


class TestErrors:
    @pytest.fixture(autouse=True)
    def _clean_env(self, monkeypatch):
        for var in ("MECARI_BIN", "KEIHAN_PUBLIC_MODEL", "KEIHAN_ACCENT_MODEL"):
            monkeypatch.delenv(var, raising=False)

    def test_unknown_mode(self, tmp_path):
        with pytest.raises(ValueError, match="mode must be one of"):
            analyze("雨", mode="tokyo", binary=str(tmp_path), model=str(tmp_path))

    def test_accent_model_only_for_two_stage(self, tmp_path):
        with pytest.raises(ValueError, match="accent_model is only for mode='two_stage'"):
            analyze("雨", binary="b", model="m", accent_model="a")

    def test_missing_binary_setting(self):
        with pytest.raises(MecariKeihanError, match="MECARI_BIN"):
            analyze("雨", model="m")

    def test_missing_model_setting(self, tmp_path):
        binary = tmp_path / "mecari_analyze_main"
        binary.write_text("")
        with pytest.raises(MecariKeihanError, match="KEIHAN_PUBLIC_MODEL"):
            analyze("雨", binary=str(binary))

    def test_missing_accent_model_setting(self, tmp_path):
        (tmp_path / "b").write_text("")
        (tmp_path / "m").write_text("")
        with pytest.raises(MecariKeihanError, match="KEIHAN_ACCENT_MODEL"):
            analyze("雨", mode="two_stage", binary=str(tmp_path / "b"), model=str(tmp_path / "m"))

    def test_binary_file_not_found(self, tmp_path, monkeypatch):
        monkeypatch.setenv("MECARI_BIN", str(tmp_path / "nope"))
        with pytest.raises(MecariKeihanError, match="not found.*MECARI_BIN"):
            analyze("雨", model="m")

    def test_model_file_not_found(self, tmp_path):
        (tmp_path / "b").write_text("")
        with pytest.raises(MecariKeihanError, match="model file not found"):
            analyze("雨", binary=str(tmp_path / "b"), model=str(tmp_path / "nope.bin"))
