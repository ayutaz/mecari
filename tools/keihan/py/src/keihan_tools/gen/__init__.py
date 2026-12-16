# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
from __future__ import annotations

from .prompts import Prompt
from .store import GenRecord


def generate(generator: str, prompt: Prompt, n: int, *, base_url: str | None = None, deadline_at: float | None = None) -> list[GenRecord]:
    """generator = "codex" なら Codex、それ以外は vLLM サーバ（base_url 必須）。"""
    if generator == "codex":
        from .codex_runner import generate_codex

        return generate_codex(prompt, n)
    from .vllm_runner import MODELS, generate_vllm

    if generator not in MODELS:
        raise ValueError(f"unknown generator: {generator}")
    if not base_url:
        raise ValueError("base_url is required for open models")
    return generate_vllm(generator, prompt, n, base_url=base_url, deadline_at=deadline_at)
