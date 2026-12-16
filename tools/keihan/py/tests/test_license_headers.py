# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""フォークの著作権表記を確かめる（取り込んだ google/mecari の main（FORK_BASE）との差分から機械的に選ぶ）。

- フォークで新しく作ったファイル: 先頭に FORK_LINE があり、本家（Google）の著作権行が無い。
- 本家のファイルを変更したもの: 本家の著作権行の直後の行が MODIFIED_LINE（Apache-2.0 §4(b)）。
"""
import re
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[4]
FORK_BASE = "2ec33bb6b3d29c5dee03e869b9fabefb371e2146"  # 取り込んだ google/mecari の main。本家をリベースで取り込んだら更新する
FORK_LINE = "Copyright 2026 The Mecari Keihan fork contributors."
MODIFIED_LINE = "Modified 2026 by The Mecari Keihan fork contributors."
UPSTREAM = re.compile(r"^(\W*)Copyright \d{4} Google LLC\.?\s*$")
HEAD_LINES = 20
# 著作権表記を付けない種類（文書・データ・設定）
SKIP_DIRS = ("docs/", ".claude/")
SKIP_SUFFIXES = {".md", ".json", ".jsonl", ".tsv", ".ltsv", ".mcorpus", ".lock", ".txt"}
SKIP_NAMES = {".gitignore", ".python-version", "NOTICE"}


def _git(*args: str) -> str:
    try:
        return subprocess.run(["git", "-C", str(ROOT), *args], check=True, capture_output=True,
                              text=True).stdout
    except (OSError, subprocess.CalledProcessError):
        pytest.skip("git の履歴（フォーク元のコミット）が無い")


def _changed(diff_filter: str) -> list[str]:
    _git("cat-file", "-e", FORK_BASE + "^{commit}")
    out = []
    for p in _git("diff", f"--diff-filter={diff_filter}", "--name-only", FORK_BASE).splitlines():
        path = Path(p)
        if not p or p.startswith(SKIP_DIRS) or path.suffix in SKIP_SUFFIXES or path.name in SKIP_NAMES:
            continue
        out.append(p)
    return out


def _head(p: str) -> list[str]:
    with open(ROOT / p, encoding="utf-8") as f:
        return [ln.rstrip("\n") for _, ln in zip(range(HEAD_LINES), f)]


def test_new_files_carry_the_fork_copyright():
    added = _changed("A")
    assert "mecari/keihan/two_stage_analyzer.cc" in added and "tools/keihan/bazel.sh" in added
    # Python のパッケージ（E3）も対象に入っていること
    assert "python/mecari_keihan/src/mecari_keihan/__init__.py" in added
    assert "python/mecari_keihan/pyproject.toml" in added
    missing = [p for p in added if not any(FORK_LINE in ln for ln in _head(p))]
    upstream = [p for p in added if any(UPSTREAM.match(ln) for ln in _head(p))]
    assert missing == []
    assert upstream == []


def test_modified_upstream_files_keep_google_line_and_add_modified_line():
    modified = _changed("M")
    assert "mecari/mecari_analyze_main.cc" in modified
    bad = []
    for p in modified:
        head = _head(p)
        for i, ln in enumerate(head):
            m = UPSTREAM.match(ln)
            if m:
                if i + 1 >= len(head) or head[i + 1] != m.group(1) + MODIFIED_LINE:
                    bad.append(p)
                break
        else:
            # 本家で著作権行の無いファイル（web デモの index.html・index.css）は、
            # 先頭近くのコメントに MODIFIED_LINE だけを置く
            if not any(MODIFIED_LINE in ln for ln in head):
                bad.append(p + "（本家の著作権行も、変更の表記も無い）")
    assert bad == []


def test_web_demo_files_without_upstream_header_are_checked():
    modified = _changed("M")
    for p in ("mecari/web_demo/index.html", "mecari/web_demo/index.css"):
        assert p in modified
        assert not any(UPSTREAM.match(ln) for ln in _head(p))


def test_notice_describes_the_fork():
    text = (ROOT / "NOTICE").read_text(encoding="utf-8")
    assert "google/mecari" in text
    assert "The Mecari Keihan fork contributors" in text
    assert "tools/keihan" in text


def _notice_bullet(text: str, needle: str) -> str:
    """NOTICE の箇条書きのうち needle を含む 1 項目（次の "- " まで）。"""
    start = text.index(needle)
    start = text.rindex("\n- ", 0, start) + 1
    end = text.find("\n- ", start + 2)
    return " ".join(text[start:end if end >= 0 else None].split())


def test_notice_treats_function_surfaces_as_cc_by_sa_conservatively():
    bullet = _notice_bullet((ROOT / "NOTICE").read_text(encoding="utf-8"), "kFunctionSurfaces")
    assert "BSD-3-Clause" in bullet
    assert "conservatively" in bullet and "CC BY-SA 4.0" in bullet
    assert "Japanese Wikipedia contributors" in bullet


def test_notice_attributes_cpjd_with_its_url_and_paper():
    text = (ROOT / "NOTICE").read_text(encoding="utf-8")
    assert "https://sites.google.com/site/shinnosuketakamichi/research-topics/cpjd_corpus" in text
    assert "LREC 2018" in text and "L18-1067" in text
