# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""2 段構成の発音制約の検証: 1 段目と 2 段目の mcorpus の発音が一致するか比べる。"""
from __future__ import annotations

import re
import sys
from collections import Counter
from dataclasses import dataclass, field
from pathlib import Path

_TOKEN = re.compile(r"([^(){}]+)\(([^()]*)\)|\{[^{}]*\}|[^(){}]+")
_ACCENT = re.compile(r"\^L|_\d+|[\^!]")


@dataclass
class Mismatch:
    line_no: int
    stage1: str
    stage2: str
    reason: str  # missing_candidate | segmentation | pron | other


@dataclass
class ProbeResult:
    total: int
    identical: int
    mismatches: list[Mismatch] = field(default_factory=list)


def _parse(line: str) -> list[tuple[str, str]] | None:
    """[(表層, アクセント記号を除いた発音)] を返す。解析できなければ None。"""
    pos, out = 0, []
    for m in _TOKEN.finditer(line):
        if m.start() != pos:
            return None
        if m.group(1) is None:  # {sil-m} や発音の無い記号（。「 等）
            out.append((m.group(0), ""))
        else:
            out.append((m.group(1), _ACCENT.sub("", m.group(2))))
        pos = m.end()
    return out if pos == len(line) else None


def _lines(p: Path) -> list[str]:
    ls = Path(p).read_text(encoding="utf-8").split("\n")
    return ls[:-1] if ls and ls[-1] == "" else ls


def compare_prons(stage1_mcorpus: Path, stage2_mcorpus: Path) -> ProbeResult:
    l1, l2 = _lines(stage1_mcorpus), _lines(stage2_mcorpus)
    res = ProbeResult(total=len(l1), identical=0)
    for i, a in enumerate(l1, 1):
        b = l2[i - 1] if i <= len(l2) else ""
        pa, pb = _parse(a), _parse(b)
        if not b.strip():
            reason = "missing_candidate"
        elif pa is None or pb is None:
            reason = "other"
        elif [s for s, _ in pa] != [s for s, _ in pb]:
            reason = "segmentation"
        elif pa != pb:
            reason = "pron"
        else:
            res.identical += 1
            continue
        res.mismatches.append(Mismatch(i, a, b, reason))
    return res


def main(argv: list[str] | None = None) -> None:
    a, b = (argv or sys.argv[1:])[:2]
    r = compare_prons(Path(a), Path(b))
    c = Counter(m.reason for m in r.mismatches)
    print(f"total={r.total} identical={r.identical} rate={r.identical / max(r.total, 1):.4%} {dict(c)}")
    for m in r.mismatches[:8]:
        print(f"[{m.reason}] L{m.line_no}\n  s1: {m.stage1}\n  s2: {m.stage2}")


if __name__ == "__main__":
    main()
