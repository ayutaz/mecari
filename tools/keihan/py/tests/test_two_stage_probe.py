# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
from pathlib import Path

from keihan_tools.two_stage_probe import compare_prons


def _w(p: Path, lines: list[str]) -> Path:
    p.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return p


def test_identical_files(tmp_path):
    a = _w(tmp_path / "a", ["気温(^きおん)は(わ)", "上がる(^あがる)"])
    b = _w(tmp_path / "b", ["気温(^きおん)は(わ)", "上がる(^あがる)"])
    r = compare_prons(a, b)
    assert r.total == 2 and r.identical == 2 and r.mismatches == []


def test_accent_difference_is_ignored(tmp_path):
    a = _w(tmp_path / "a", ["気温(^きおん)は(わ)25(^に! じゅー ^ご!)"])
    b = _w(tmp_path / "b", ["気温(き^おん)は(わ)25(に^ じゅー ご_2)"])
    assert compare_prons(a, b).identical == 1


def test_pron_difference(tmp_path):
    a = _w(tmp_path / "a", ["気温(^きおん)は(わ)"])
    b = _w(tmp_path / "b", ["気温(^きうん)は(わ)"])
    r = compare_prons(a, b)
    assert r.identical == 0
    assert r.mismatches[0].reason == "pron"
    assert r.mismatches[0].line_no == 1


def test_segmentation_difference(tmp_path):
    a = _w(tmp_path / "a", ["気温(^きおん)は(わ)"])
    b = _w(tmp_path / "b", ["気(^き)温(おん)は(わ)"])
    assert compare_prons(a, b).mismatches[0].reason == "segmentation"


def test_missing_candidate(tmp_path):
    a = _w(tmp_path / "a", ["気温(^きおん)は(わ)", "上がる(^あがる)"])
    b = _w(tmp_path / "b", ["気温(^きおん)は(わ)", ""])
    r = compare_prons(a, b)
    assert r.mismatches[0].reason == "missing_candidate" and r.mismatches[0].line_no == 2


def test_other_unparseable(tmp_path):
    a = _w(tmp_path / "a", ["気温(^きおん)は(わ)"])
    b = _w(tmp_path / "b", ["気温(^きおん"])
    assert compare_prons(a, b).mismatches[0].reason == "other"


def test_pause_marker_tokens(tmp_path):
    a = _w(tmp_path / "a", ["上がる(^あがる)。{sil-m}"])
    b = _w(tmp_path / "b", ["上がる(あ^がる)。{sil-m}"])
    assert compare_prons(a, b).identical == 1
