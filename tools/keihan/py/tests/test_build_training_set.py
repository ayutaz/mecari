# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
import json

import pytest

from keihan_tools.build_training_set import build_training_set


def _jsonl(path, recs):
    path.write_text("\n".join(json.dumps(r, ensure_ascii=False) for r in recs) + "\n", encoding="utf-8")
    return path


def _rec(text, source="codex", **kw):
    d = {"text": text, "source": source, "generator": "g", "prompt_id": "p1", "created_at": "2026-12-15"}
    d.update(kw)
    return d


def fake_labeler(texts):
    return [f"{t}(^あ)" for t in texts]


def test_claude_source_raises(tmp_path):
    p = _jsonl(tmp_path / "a.jsonl", [_rec("あ"), _rec("い", source="claude", train_forbidden=True)])
    with pytest.raises(ValueError, match="claude"):
        build_training_set([p], tmp_path / "out", fake_labeler)


def test_claude_source_without_forbidden_flag_still_raises(tmp_path):
    p = _jsonl(tmp_path / "a.jsonl", [_rec("い", source="claude")])
    with pytest.raises(ValueError):
        build_training_set([p], tmp_path / "out", fake_labeler)


def test_train_forbidden_raises_regardless_of_source(tmp_path):
    p = _jsonl(tmp_path / "a.jsonl", [_rec("あ", source="codex", train_forbidden=True)])
    with pytest.raises(ValueError, match="train_forbidden"):
        build_training_set([p], tmp_path / "out", fake_labeler)


def test_missing_source_raises(tmp_path):
    r = _rec("あ")
    del r["source"]
    p = _jsonl(tmp_path / "a.jsonl", [r])
    with pytest.raises(ValueError, match="source"):
        build_training_set([p], tmp_path / "out", fake_labeler)
    assert not (tmp_path / "out" / "train.jsonl").exists()


def test_manifest_counts_per_source(tmp_path):
    a = _jsonl(tmp_path / "a.jsonl", [_rec("あ"), _rec("い"), _rec("う", source="open-llm")])
    (tmp_path / "jmd_sample.txt").write_text("えー\nおー\n", encoding="utf-8")
    c = _jsonl(tmp_path / "c.jsonl", [_rec("か", source="cpjd", mcorpus="か(^か)")])
    man = build_training_set([a, tmp_path / "jmd_sample.txt", c], tmp_path / "out", fake_labeler)
    assert man.counts == {"codex": 2, "cpjd": 1, "jmd": 2, "open-llm": 1}
    assert man.total == 6 and man.claude_records == 0
    saved = json.loads((tmp_path / "out" / "manifest.json").read_text(encoding="utf-8"))
    assert saved["counts"] == man.counts and saved["claude_records"] == 0
    lines = (tmp_path / "out" / "train.jsonl").read_text(encoding="utf-8").splitlines()
    assert len(lines) == 6 and all(json.loads(x)["mcorpus"] for x in lines)


def test_unlabeled_without_labeler_raises(tmp_path):
    p = _jsonl(tmp_path / "a.jsonl", [_rec("あ")])
    with pytest.raises(ValueError, match="labeler"):
        build_training_set([p], tmp_path / "out")
