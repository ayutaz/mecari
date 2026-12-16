# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""web デモ（GitHub Pages）の帰属: フッターと、サイトに置く NOTICE・LICENSE-DATA.md。

WASM は Wiktionary 由来の重み（CC BY-SA 4.0）と UniDic 由来の一覧（BSD-3-Clause）を含むので、
デモのページに帰属を出し、サイトに通知のファイルを置く。ブラウザでの確認は Playwright で別に行う。
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
DEMO = ROOT / "mecari" / "web_demo"


def test_index_html_has_attribution_footer_after_main():
    html = (DEMO / "index.html").read_text(encoding="utf-8")
    m = re.search(r'<footer id="mecari-license-footer"[^>]*>(.*?)</footer>', html, re.S)
    assert m, "footer missing"
    assert html.index("</main>") < m.start() < html.index("</body>")
    footer = m.group(1)
    for href in ("https://ja.wiktionary.org/", "https://creativecommons.org/licenses/by-sa/4.0/",
                 "NOTICE.txt", "LICENSE-DATA.md"):
        assert f'href="{href}"' in footer, href
    for word in ("ja.wiktionary", "CC BY-SA 4.0", "UniDic", "BSD-3-Clause"):
        assert word in footer, word


def test_build_script_copies_notice_and_license_data_into_the_site():
    sh = (DEMO / "build_and_copy_to.sh").read_text(encoding="utf-8")
    assert '"${repo_root}/NOTICE" "${out_dir}/NOTICE.txt"' in sh
    assert '"${repo_root}/data/keihan/LICENSE-DATA.md" "${out_dir}/LICENSE-DATA.md"' in sh
    assert '"${out_dir}/NOTICE.txt" "${out_dir}/LICENSE-DATA.md"' in sh  # chmod 0644


def test_pages_workflow_checks_the_notice_files():
    yml = (ROOT / ".github" / "workflows" / "pages.yml").read_text(encoding="utf-8")
    m = re.search(r"for f in (.*?); do", yml, re.S)
    assert m and "NOTICE.txt" in m.group(1).split() and "LICENSE-DATA.md" in m.group(1).split()


def test_pages_downloads_models_from_the_upstream_release():
    """このフォークの最新 Release は京阪式の資産（本家のモデルを含まない）なので、デモのモデルは本家の Release から取る。"""
    yml = (ROOT / ".github" / "workflows" / "pages.yml").read_text(encoding="utf-8")
    assert "MODEL_REPO: google/mecari" in yml
    step = yml[yml.index("Download models from"):yml.index("Configure Pages")]
    assert step.count('--repo "${MODEL_REPO}"') == 2, step
    assert '--repo "${REPO}"' not in step
