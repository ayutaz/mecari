# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""gen の実行部は、このブランチの中のファイルを読む（別ブランチ・別クローンを参照しない）。
リポジトリの外のデータ（作業ディレクトリ、CPJD、Wikipedia の文）は環境変数で差し替えられる。"""
import json
import os
import subprocess
import sys
from pathlib import Path

from keihan_tools.gen import mass, run_c2, run_mass

ROOT = Path(__file__).resolve().parents[4]


def test_review_dir_is_in_tree():
    assert run_c2.REVIEW_DIR == ROOT / "tools/keihan/review"
    assert (run_c2.REVIEW_DIR / run_c2.REVIEW_NAME).is_file()


def test_eval_texts_come_from_the_in_tree_file():
    path = ROOT / "data/keihan/eval/claude_eval_sentences.jsonl"
    want = {mass.norm(json.loads(x)["text"]) for x in path.read_text(encoding="utf-8").splitlines() if x.strip()}
    assert len(want) == 100
    assert run_mass.eval_texts() == want
    assert "origin/" not in run_mass.EVAL_SOURCE and run_mass.EVAL_SOURCE == "data/keihan/eval/claude_eval_sentences.jsonl"


def test_outside_data_paths_can_be_overridden(tmp_path):
    env = dict(os.environ, KEIHAN_C2_WORK=str(tmp_path / "w"), KEIHAN_CPJD_DIR=str(tmp_path / "cpjd"),
               KEIHAN_WIKI_SENTENCES=str(tmp_path / "wiki.txt"))
    code = ("from keihan_tools.gen import run_c2, run_mass; "
            "print(run_c2.WORK); print(run_c2.CPJD); print(run_mass.WIKI); print(run_mass.WORK_M)")
    out = subprocess.run([sys.executable, "-c", code], env=env, capture_output=True, text=True,
                         check=True).stdout.split()
    assert out == [str(tmp_path / "w"), str(tmp_path / "cpjd"), str(tmp_path / "wiki.txt"), str(tmp_path / "w/mass")]
