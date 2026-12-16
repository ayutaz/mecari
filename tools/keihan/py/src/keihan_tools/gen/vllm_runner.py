# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""vast.ai 上の vLLM（OpenAI 互換サーバ）へ HTTP で投げる。"""
from __future__ import annotations

import time

from .prompts import Prompt, build, parse_lines
from .store import GenRecord, now_iso

# HF リポジトリ ID（C2 で Hugging Face 上で確認済み: いずれも Apache-2.0、gated なし。ここ 1 箇所のみ）。
MODELS: dict[str, str] = {
    "gpt-oss-120b": "openai/gpt-oss-120b",
    "qwen3-swallow-32b": "tokyotech-llm/Qwen3-Swallow-32B-RL-v0.2",
    "gemma-4": "google/gemma-4-31B-it",
}


def chat(
    base_url: str, model: str, text: str, *, post=None, temperature: float = 1.0, timeout: float = 600,
    deadline_at: float | None = None, api_key: str | None = None,
) -> str:
    if deadline_at is not None:  # vast.session の期限を超えて送信・待機しない
        from ..vast import BudgetExceeded

        left = deadline_at - time.time()
        if left <= 0:
            raise BudgetExceeded("deadline reached; not sending request")
        rem = min(float(timeout), left)
        # requests は (connect, read) を別々に数えるので、合計が残り時間以下になるよう分ける。
        # 時間が残っている間だけ各 0.1 秒の下限を許す。read は無通信時間の上限（ストリーミングでない前提）。
        connect = max(0.1, min(10.0, rem / 2))
        timeout = (connect, max(0.1, rem - connect))
    if post is None:
        import requests

        post = requests.post
    kw = {"headers": {"Authorization": f"Bearer {api_key}"}} if api_key else {}
    r = post(
        base_url.rstrip("/") + "/v1/chat/completions",
        json={"model": model, "messages": [{"role": "user", "content": text}], "temperature": temperature},
        timeout=timeout, **kw,
    )
    r.raise_for_status()
    return r.json()["choices"][0]["message"]["content"]


def generate_vllm(
    generator: str, prompt: Prompt, n: int, *, base_url: str, post=None, deadline_at: float | None = None
) -> list[GenRecord]:
    raw = chat(base_url, MODELS[generator], build(prompt, n), post=post, deadline_at=deadline_at)
    ts = now_iso()
    return [GenRecord(ln, "open-llm", generator, prompt.id, ts) for ln in parse_lines(raw, n)]
