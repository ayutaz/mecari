# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""学習データの組み立て。出典を検査し、出典ごとの件数を manifest.json に記録する。

入力:
  - .jsonl: 1 行 1 レコード。必須 `source`、`text`。任意 `mcorpus`（付与済みの京阪記法）、`generator`, `prompt_id`, `created_at`。
  - .txt: 1 行 1 文。出典はファイル名の先頭（jmd / cpjd / wikipedia）で決める（CPJD は CC BY-SA 4.0）。
    JMD は非商用のライセンスのため学習には使わない（E2 以降の組み立ては keihan_tools.e2_data で、jmd を拒否する）。
    下の LICENSES の jmd の値は初期の記述のまま残したもので、確かめていない。
拒否（ValueError）:
  - `source` が無い、許可リスト外（"claude" を含む）、`train_forbidden: true`（出典を問わない）。
Claude が書いた文は学習に入れない（manifest の claude_records は常に 0）。
`mcorpus` が無いレコードは `labeler`（文のリスト -> mcorpus 行のリスト）で付与する。labeler が無ければ ValueError。
出力: out/train.jsonl と out/manifest.json（out はディレクトリ）。
"""
from __future__ import annotations

import collections
import json
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable

ALLOWED_SOURCES = ("codex", "open-llm", "jmd", "cpjd", "wikipedia")
TXT_PREFIXES = ("jmd", "cpjd", "wikipedia")
LICENSES = {
    "jmd": "CC BY 4.0",
    "cpjd": "CC BY-SA 4.0",
    "wikipedia": "CC BY-SA 4.0 (Wikipedia)",
    "codex": "generated",
    "open-llm": "generated",
}


@dataclass
class Manifest:
    counts: dict[str, int] = field(default_factory=dict)
    total: int = 0
    claude_records: int = 0
    licenses: dict[str, str] = field(default_factory=dict)

    def to_json(self) -> dict:
        return {"counts": self.counts, "total": self.total, "claude_records": self.claude_records,
                "licenses": self.licenses}


def _check(rec: dict, where: str) -> str:
    if "source" not in rec or not rec["source"]:
        raise ValueError(f"{where}: source 欄がない")
    if rec.get("train_forbidden") is True:
        raise ValueError(f"{where}: train_forbidden のレコードは学習に使えない（source={rec['source']}）")
    src = rec["source"]
    if src == "claude":
        raise ValueError(f"{where}: source=claude は学習に使えない")
    if src not in ALLOWED_SOURCES:
        raise ValueError(f"{where}: 未知の source {src!r}")
    if not isinstance(rec.get("text"), str) or not rec["text"].strip():
        raise ValueError(f"{where}: text が空")
    return src


def _read_records(path: Path) -> list[tuple[dict, str]]:
    out = []
    if path.suffix == ".jsonl":
        for i, ln in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            if ln.strip():
                out.append((json.loads(ln), f"{path.name}:{i}"))
    elif path.suffix == ".txt":
        src = next((p for p in TXT_PREFIXES if path.stem.lower().startswith(p)), None)
        if src is None:
            raise ValueError(f"{path.name}: .txt はファイル名が jmd / cpjd / wikipedia で始まる必要がある")
        for i, ln in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            if ln.strip():
                out.append(({"text": ln.strip(), "source": src}, f"{path.name}:{i}"))
    else:
        raise ValueError(f"{path.name}: 未対応の拡張子")
    return out


def build_training_set(inputs: list[Path], out: Path,
                       labeler: Callable[[list[str]], list[str]] | None = None) -> Manifest:
    # 先に全件を検査する（1 件でも不正なら何も書かない）
    recs: list[dict] = []
    for p in inputs:
        for rec, where in _read_records(Path(p)):
            _check(rec, where)
            recs.append(rec)
    todo = [r for r in recs if not r.get("mcorpus")]
    if todo:
        if labeler is None:
            raise ValueError("mcorpus の無いレコードがあるが labeler が無い")
        labeled = labeler([r["text"] for r in todo])
        if len(labeled) != len(todo):
            raise ValueError("labeler の出力行数が合わない")
        for r, m in zip(todo, labeled):
            r["mcorpus"] = m
    counts = collections.Counter(r["source"] for r in recs)
    man = Manifest(counts=dict(sorted(counts.items())), total=len(recs), claude_records=counts.get("claude", 0),
                   licenses={s: LICENSES[s] for s in sorted(counts)})
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    with open(out / "train.jsonl", "w", encoding="utf-8") as f:
        for r in recs:
            f.write(json.dumps(r, ensure_ascii=False) + "\n")
    (out / "manifest.json").write_text(json.dumps(man.to_json(), ensure_ascii=False, indent=2) + "\n",
                                       encoding="utf-8")
    return man
