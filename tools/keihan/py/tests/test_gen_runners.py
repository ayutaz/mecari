# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
import json

import pytest

from keihan_tools.gen import generate
from keihan_tools.gen.codex_runner import generate_codex
from keihan_tools.gen.prompts import Prompt, build
from keihan_tools.gen.vllm_runner import generate_vllm


def test_prompt_uses_examples_from_file(tmp_path):
    f = tmp_path / "ex.jsonl"
    f.write_text(json.dumps({"standard": "STD1", "dialect": "DIA1"}) + "\n", encoding="utf-8")
    t = build(Prompt(id="p", examples_path=f), 3)
    assert "STD1" in t and "DIA1" in t and "3 文" in t


def test_codex_records_source():
    recs = generate_codex(Prompt(id="p"), 2, run_fn=lambda t: "a\n\nb\nc\n")
    assert [r.text for r in recs] == ["a", "b"]
    assert {r.source for r in recs} == {"codex"}


def test_vllm_records_source():
    class R:
        def raise_for_status(self): pass
        def json(self): return {"choices": [{"message": {"content": "x\ny"}}]}

    seen = {}

    def post(url, json, timeout):
        seen["url"] = url
        return R()

    recs = generate_vllm("gemma-4", Prompt(id="p"), 5, base_url="http://h:1/", post=post)
    assert seen["url"] == "http://h:1/v1/chat/completions"
    assert {r.source for r in recs} == {"open-llm"} and len(recs) == 2


def test_generate_validates():
    with pytest.raises(ValueError):
        generate("gemma-4", Prompt(id="p"), 1)
    with pytest.raises(ValueError):
        generate("nope", Prompt(id="p"), 1, base_url="x")
