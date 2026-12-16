# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""プロンプト組み立て。指示文のみここで書き、few-shot の例文は CPJD 大阪話者の対訳データ
（CC BY-SA 4.0、C2 が供給）を実行時に JSONL（{"standard": ..., "dialect": ...}）から読む。
例文をこのファイルに書いてはならない。"""
from __future__ import annotations

import json
import random
from dataclasses import dataclass
from pathlib import Path

INSTRUCTION = (
    "あなたは大阪府の話者です。日常会話で自然に使われる大阪弁の文を書いてください。"
    "共通語を機械的に置き換えた文ではなく、実際の話し言葉の語彙・語尾・音の崩れを反映してください。"
    "出力は 1 行に 1 文とし、番号・記号・説明・括弧書きは付けないでください。"
)


@dataclass(frozen=True)
class Prompt:
    id: str
    instruction: str = INSTRUCTION
    examples_path: Path | None = None  # CPJD 対訳 JSONL。None なら few-shot なし
    n_shots: int = 8
    topic: str | None = None
    seed: int = 0


def load_examples(path: Path) -> list[dict]:
    with Path(path).open(encoding="utf-8") as f:
        return [json.loads(line) for line in f if line.strip()]


def build(prompt: Prompt, n: int) -> str:
    parts = [prompt.instruction]
    if prompt.topic:
        parts.append(f"話題: {prompt.topic}")
    if prompt.examples_path:
        ex = load_examples(prompt.examples_path)
        random.Random(prompt.seed).shuffle(ex)
        parts.append("次は共通語と大阪話者の発話の対訳の例です。")
        for e in ex[: prompt.n_shots]:
            parts.append(f"共通語: {e['standard']}\n大阪弁: {e['dialect']}")
    parts.append(f"大阪弁の文を {n} 文、1 行に 1 文で出力してください。")
    return "\n\n".join(parts)


def parse_lines(raw: str, n: int) -> list[str]:
    lines = [ln.strip() for ln in raw.splitlines() if ln.strip()]
    return lines[:n]
