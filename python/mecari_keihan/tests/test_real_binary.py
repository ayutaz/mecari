# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""本物の mecari_analyze_main と公開モデルでの確認。

MECARI_BIN（E2c 以降のビルド）と KEIHAN_PUBLIC_MODEL（mecari_prons_pitch.bin）が無ければ skip。
2 段構成は KEIHAN_ACCENT_MODEL（京阪式のモデル）も要る。
"""
import os
import re

import pytest

from mecari_keihan import analyze


def _have(*names: str) -> bool:
    return all(os.path.isfile(os.environ.get(n, "")) for n in names)


needs_public = pytest.mark.skipif(not _have("MECARI_BIN", "KEIHAN_PUBLIC_MODEL"),
                                  reason="MECARI_BIN と KEIHAN_PUBLIC_MODEL が無い")
# 1 部分なら "HL"、複数部分なら "HH HH HL"（アクセントの無い部分は "-"）
PITCH = re.compile(r"^(?:[HL]+|-)(?: (?:[HL]+|-))*$")


@needs_public
def test_every_token_has_a_pitch():
    tokens = analyze("雨が降ってるねん")
    assert "".join(t["surface"] for t in tokens) == "雨が降ってるねん"
    assert tokens
    for t in tokens:
        assert t["pitch"] and PITCH.match(t["pitch"]), t
        assert t["low_onset"] in ("true", "false"), t
        assert t["sentence"] == 0


@needs_public
def test_pitch_length_matches_pron_moras_of_a_plain_word():
    (token,) = [t for t in analyze("箸") if t["surface"] == "箸"]
    # 箸は 2 拍。高低も 2 拍分
    assert len(token["pitch"]) == 2


@needs_public
def test_multiple_sentences_and_rules_mode():
    tokens = analyze("雨が降る。\n晴れた。", mode="rules")
    assert {t["sentence"] for t in tokens} == {0, 1}
    assert all(t["pitch"] for t in tokens if t["pron"] and not t["pron"].startswith("sil"))


@pytest.mark.skipif(not _have("MECARI_BIN", "KEIHAN_PUBLIC_MODEL", "KEIHAN_ACCENT_MODEL"),
                    reason="KEIHAN_ACCENT_MODEL（京阪式のモデル）が無い")
def test_two_stage_mode():
    tokens = analyze("雨が降ってるねん", mode="two_stage")
    assert "".join(t["surface"] for t in tokens) == "雨が降ってるねん"
    assert all(t["pitch"] and PITCH.match(t["pitch"]) for t in tokens)
