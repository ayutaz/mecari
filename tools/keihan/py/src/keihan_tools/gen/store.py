# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""生成結果の保存。source は必ず書き、codex / open-llm 以外は拒否する（B5 が claude / 欠落を弾く）。"""
from __future__ import annotations

import json
from datetime import datetime, timezone
from dataclasses import asdict, dataclass, field
from pathlib import Path
from typing import Literal

VALID_SOURCES = ("codex", "open-llm")
DEFAULT_DIR = Path("data/keihan/gen")


@dataclass(frozen=True)
class GenRecord:
    text: str
    source: Literal["codex", "open-llm"]
    generator: str
    prompt_id: str
    created_at: str
    meta: dict = field(default_factory=dict)  # 任意（試作の課題・入力文・モデル ID など）


def path_for(generator: str, root: Path = DEFAULT_DIR) -> Path:
    return Path(root) / f"{generator}.jsonl"


def append(records: list[GenRecord], path: Path) -> None:
    """全件検証してから書く（不正が 1 件でもあれば何も書かない）。"""
    for r in records:
        if r.source not in VALID_SOURCES:
            raise ValueError(f"invalid source: {r.source!r}")
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a", encoding="utf-8") as f:
        for r in records:
            d = asdict(r)
            if not d["meta"]:  # meta が空なら従来どおり 5 項目
                del d["meta"]
            f.write(json.dumps(d, ensure_ascii=False) + "\n")


def now_iso() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
