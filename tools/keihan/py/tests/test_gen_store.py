# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
import json

import pytest

from keihan_tools.gen.store import GenRecord, append, path_for


def rec(**kw):
    d = dict(text="x", source="codex", generator="codex", prompt_id="p1", created_at="2026-01-01T00:00:00Z")
    d.update(kw)
    return GenRecord(**d)


def test_append_writes_source(tmp_path):
    p = path_for("codex", tmp_path)
    assert p == tmp_path / "codex.jsonl"
    append([rec(), rec(source="open-llm", generator="gemma-4")], p)
    rows = [json.loads(line) for line in p.read_text(encoding="utf-8").splitlines()]
    assert [r["source"] for r in rows] == ["codex", "open-llm"]
    assert set(rows[0]) == {"text", "source", "generator", "prompt_id", "created_at"}


@pytest.mark.parametrize("bad", ["claude", "", None])
def test_invalid_source_rejected(tmp_path, bad):
    p = tmp_path / "a.jsonl"
    with pytest.raises(ValueError):
        append([rec(source=bad)], p)
    assert not p.exists()


def test_append_is_atomic_on_bad_batch(tmp_path):
    p = tmp_path / "a.jsonl"
    with pytest.raises(ValueError):
        append([rec(), rec(source="claude")], p)
    assert not p.exists()


def test_append_appends(tmp_path):
    p = tmp_path / "sub" / "a.jsonl"
    append([rec()], p)
    append([rec(text="y")], p)
    assert len(p.read_text(encoding="utf-8").splitlines()) == 2


def test_append_keeps_meta_when_given(tmp_path):
    p = tmp_path / "a.jsonl"
    append([rec(meta={"task": "convert", "index": 0})], p)
    assert json.loads(p.read_text(encoding="utf-8"))["meta"] == {"task": "convert", "index": 0}
