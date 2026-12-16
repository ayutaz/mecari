# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""Task C2 Step 3: 量産。

ユーザーの確認は行わない（ユーザーは評価しないと決めた）。代わりに、事前に決めた機械的な関門（gate）で
試作から生成元を選び、通った生成元に量を均等に割り振る。Claude は文を書かない・読んで選ばない。
失敗型の検査は規則（fail_types）だけで行う。
"""
from __future__ import annotations

import hashlib
import json
import random
import re
from collections import Counter
from pathlib import Path

from . import c2
from .store import now_iso

# ---- 関門（事前に決めた値。controller の判断） ----
GATE = {"max_copy_rate": 0.30, "min_marker_rate": 0.70, "max_mismatches": 0}

# 指示文に挙げた大阪弁の文法標識（FREE_TASK: 文末の や／ねん／やん、否定の へん／ひん、はる）。
# 機械的な近似: 「や」は文末（句読点・文の終わりの直前、終助詞が続いてもよい）か、けど／から／し が続く節末だけを数える。
_END = r"(?=[。！？!?…、」]|$)"
MARKERS = {
    "や（文末）": re.compile(r"や(?:ろ|で|な|ね|わ)?(?:な|ね|わ|か)?" + _END + r"|や(?:けど|から|し[、,])"),
    "ねん": re.compile(r"ねん"),
    "やん": re.compile(r"やん"),
    "へん": re.compile(r"へん"),
    "ひん": re.compile(r"ひん"),
    "はる": re.compile(r"は(?:る|った|って|ります|りま|らへん|れへん)"),
}

_PUNCT = re.compile(r"[\s　。、．，.,!！?？「」『』（）()…・]")


def norm(text: str) -> str:
    """比較用: 空白と句読点・括弧だけを除く（文字は変えない）。"""
    return _PUNCT.sub("", text)


def markers_in(text: str) -> list[str]:
    return [k for k, p in MARKERS.items() if p.search(text)]


def has_marker(text: str) -> bool:
    return bool(markers_in(text))


def _v1_mismatches(recs: list[dict]) -> int:
    """v1 の試作は行数が多いと先頭だけ使っていた。meta.lines_returned と保存件数が違う課題を数える。"""
    by_task: dict[str, list[dict]] = {}
    for r in recs:
        by_task.setdefault(r["meta"]["task"], []).append(r)
    n = 0
    for rows in by_task.values():
        got = {r["meta"].get("lines_returned") for r in rows} - {None}
        if got and got != {len(rows)}:
            n += 1
    return n


def gate(pilot: dict[str, list[dict]], discarded: dict[str, list], *, regenerated: set | frozenset = frozenset()) -> dict:
    """生成元ごとの関門の数値と判定。
    copy_rate: 変換課題で、出力が入力の標準語文と同じ（norm 後）割合。
    marker_rate: 全出力のうち、指示文の標識を 1 つ以上含む割合。
    mismatches: 行数が合わなかった課題の数（捨てた課題＋v1 で先頭だけ使った課題）。
    status: pass / fail / regenerate（行数の不一致があれば 1 回だけ作り直してから判定する）。"""
    out = {}
    for g, recs in pilot.items():
        conv = [r for r in recs if r["meta"]["task"] == "convert"]
        copies = sum(1 for r in conv if r["meta"].get("input") is not None and norm(r["text"]) == norm(r["meta"]["input"]))
        marked = sum(1 for r in recs if has_marker(r["text"]))
        mism = len(discarded.get(g, [])) + _v1_mismatches(recs)
        copy_rate = copies / len(conv) if conv else None
        marker_rate = marked / len(recs) if recs else None
        if mism > GATE["max_mismatches"]:
            status = "fail" if g in regenerated else "regenerate"
        elif copy_rate is None or marker_rate is None:
            status = "fail"
        else:
            ok = copy_rate <= GATE["max_copy_rate"] + 1e-9 and marker_rate >= GATE["min_marker_rate"] - 1e-9
            status = "pass" if ok else "fail"
        out[g] = {"n_convert": len(conv), "copies": copies, "copy_rate": copy_rate, "n_all": len(recs),
                  "with_marker": marked, "marker_rate": marker_rate, "mismatches": mism, "status": status}
    return out


# ---- 変換元の文と割り振り ----

_WIKI_OK = re.compile(r"^[ぁ-んァ-ヶー一-龠々〆ヵヶ、]+。$")  # 仮名・漢字・読点だけで、句点で終わる


def conversion_sources(cpjd_dir: Path, wiki_path: Path, *, n_total: int, exclude: set[str],
                       min_chars: int = 10, max_chars: int = 30, seed: int = c2.SEED) -> list[dict]:
    """変換課題の標準語文。CPJD の大阪話者が読んでいない方のセット全文、足りない分を Wikipedia 文から
    文字種・長さの条件だけで絞って固定シードで抽出。exclude（norm 済み）に入る文は使わない。"""
    _, used = c2.osaka_speaker(cpjd_dir)
    other = "common_set1.txt" if used == "common_set2.txt" else "common_set2.txt"
    lines = c2._read_numbered(Path(cpjd_dir) / other)
    out = [{"id": f"{other.split('.')[0]}-{n}", "text": t} for n, t in sorted(lines.items(), key=lambda kv: int(kv[0]))
           if norm(t) not in exclude]
    pool = []
    for i, t in enumerate(Path(wiki_path).read_text(encoding="utf-8").splitlines(), 1):
        t = t.strip()
        if min_chars <= len(t) <= max_chars and _WIKI_OK.match(t) and norm(t) not in exclude:
            pool.append({"id": f"wiki50k-{i}", "text": t})
    need = n_total - len(out)
    if need > len(pool):
        raise ValueError(f"not enough source sentences: need {need} from Wikipedia, pool has {len(pool)}")
    if need > 0:
        out += random.Random(f"{seed}:wiki").sample(pool, need)
    return out[:n_total]


# 自由生成の話題（毎回変えて重複を減らす。指示文の一部として Claude が書いた。文そのものは書かない）
TOPICS = ["天気", "食べ物", "仕事", "買い物", "家族", "学校", "電車やバス", "病院", "スポーツ", "テレビ",
          "料理", "旅行", "お金", "友達", "近所", "趣味", "携帯電話", "休みの日", "季節の行事", "健康"]


def plan(sources: list[dict], *, n_free: int, generators: list[str], conv_size: int = 15, free_size: int = 20,
         seed: int = c2.SEED) -> list[dict]:
    """量産のバッチ。変換は sources を順に conv_size ずつ、自由生成は free_size 文ずつ。
    生成元は（固定シードで並べた順に）全バッチ通しの持ち回りで割り当てる＝量が均等になる。"""
    gens = sorted(generators)
    random.Random(f"{seed}:mass-generators").shuffle(gens)
    batches = []
    for k in range(0, len(sources), conv_size):
        chunk = sources[k: k + conv_size]
        batches.append({"id": f"convert-{k // conv_size + 1:04d}", "kind": "convert", "sources": chunk,
                        "n": len(chunk), "topic": None})
    left, j = n_free, 0
    while left > 0:
        n = min(free_size, left)
        batches.append({"id": f"free-{j + 1:04d}", "kind": "free", "sources": [], "n": n, "topic": TOPICS[j % len(TOPICS)]})
        left -= n
        j += 1
    for i, b in enumerate(batches):
        b["generator"] = gens[i % len(gens)]
    return batches


PROMPT_IDS = {"convert": "c2-mass-convert-v2", "free": "c2-mass-free-v2"}


def prompt(batch: dict, rules: list[dict], pairs: list[dict]) -> str:
    """バッチの指示文。試作 v2 と同じ組み立て（検査を通った規則表、同一の対を除いた見本をバッチごとに入れ替え）。
    生成元は文面に影響しない（同じバッチなら全生成元で同じ文面）。自由生成は話題を 1 行足す。"""
    ex = c2.pick_examples(pairs, batch["id"])
    if batch["kind"] == "convert":
        return c2.pilot_prompt("convert", rules, ex, sources=[s["text"] for s in batch["sources"]])
    return c2.pilot_prompt("free", rules, ex, n=batch["n"]) + f"\n話題は「{batch['topic']}」にしてください。"


# ---- 実行 ----

def run_batch(batch: dict, complete, text: str, *, work: Path, model: str, tries: int = 2) -> dict:
    """1 バッチを書かせて保存。行数が指示と違えば 1 回だけ作り直し、それでも違えば捨てる（status=discarded）。"""
    work = Path(work)
    (work / "raw").mkdir(parents=True, exist_ok=True)
    (work / "batches").mkdir(parents=True, exist_ok=True)
    attempts, lines = [], []
    for a in range(1, tries + 1):
        raw = complete(text)
        (work / "raw" / f"{batch['id']}-{a}.txt").write_text(raw, encoding="utf-8")
        lines = c2.clean_lines(raw)
        attempts.append(len(lines))
        if len(lines) == batch["n"]:
            break
    ok = len(lines) == batch["n"]
    rec = dict(batch, status="ok" if ok else "discarded", lines=lines if ok else [], attempts=attempts,
               model=model, prompt_id=PROMPT_IDS[batch["kind"]], created_at=now_iso())
    tmp = work / "batches" / f"{batch['id']}.json.tmp"
    tmp.write_text(json.dumps(rec, ensure_ascii=False), encoding="utf-8")
    tmp.replace(work / "batches" / f"{batch['id']}.json")
    return rec


def pending(plan_: list[dict], generator: str, work: Path) -> list[dict]:
    """まだ結果ファイルの無いバッチ（途中で止まっても続きから）。"""
    return [b for b in plan_ if b["generator"] == generator and not (Path(work) / "batches" / f"{b['id']}.json").exists()]


# ---- 失敗型（規則だけ） ----

_META = re.compile(r"標準語|大阪弁(?:に|で|訳)|以下の|出力|^\W*(?:注|例)\s*[:：]")


def fail_types(text: str, inp: str | None = None) -> list[str]:
    """機械的な失敗型。copy: 入力の写し、banned: 禁止リスト、meta: 指示や説明の混入、ascii: 英字、
    length: 句読点を除いて 4 字未満か 60 字超、yade: 「やで」が 2 回以上（TV 風の多用）、no_hiragana: 平仮名なし。"""
    out = []
    n = norm(text)
    if inp is not None and n == norm(inp):
        out.append("copy")
    if any(w in text for w in c2.BANNED_WORDS) or c2.KOBE_TOU.search(text):
        out.append("banned")
    if _META.search(text):
        out.append("meta")
    if re.search(r"[A-Za-zＡ-Ｚａ-ｚ]", text):
        out.append("ascii")
    if not 4 <= len(n) <= 60:
        out.append("length")
    if text.count("やで") >= 2:
        out.append("yade")
    if not re.search(r"[ぁ-ん]", text):
        out.append("no_hiragana")
    return out


# ---- 評価文との部分一致 ----
EVAL_OVERLAP_CHARS = 10  # 評価文と 10 字以上の部分文字列（空白・句読点を除く）を共有する文は落とす


def eval_grams(eval_texts: set[str], k: int = EVAL_OVERLAP_CHARS) -> set[str]:
    """評価文（norm 済み）の k 字の部分文字列すべて。"""
    return {t[i: i + k] for t in eval_texts for i in range(len(t) - k + 1)}


def eval_overlap(text: str, grams: set[str], k: int = EVAL_OVERLAP_CHARS) -> bool:
    n = norm(text)
    return any(n[i: i + k] in grams for i in range(len(n) - k + 1))


# ---- Wikipedia 由来の行（学習にだけ使い、再配布しない。リポジトリには置かない） ----
WIKI_PREFIX = "wiki50k-"


def is_wikipedia_derived(row: dict) -> bool:
    return str(row["meta"].get("input_id") or "").startswith(WIKI_PREFIX)


def _sha(t: str) -> str:
    return hashlib.sha256(t.encode("utf-8")).hexdigest()


SOURCES = {"codex": "codex"}  # それ以外のオープンモデルは open-llm


def _source(generator: str) -> str:
    if generator == "claude" or not generator:
        raise ValueError("Claude の出力は生成データに入れない")
    return SOURCES.get(generator, "open-llm")


def build(batch_dir: Path, out_dir: Path, *, eval_texts: set[str], rejected_path: Path | None = None,
          restricted_dir: Path | None = None) -> dict:
    """バッチ結果をまとめる: 失敗型（規則）→ 評価文と同じ文 → 評価文と 10 字以上の部分一致 → 重複（norm 後、
    バッチ番号順で先のものを残す）の順に落とす。残った文のうち、Wikipedia 文を変換した行は restricted_dir
    （リポジトリの外の作業ディレクトリ）の <generator>_wiki.jsonl に書き、out_dir には文を含まない索引
    （<generator>_wiki_index.json: 件数・input_id・入力と出力の SHA-256）だけを書く。
    それ以外を <out_dir>/<generator>.jsonl、落とした文を rejected.jsonl、件数を stats として返す。"""
    grams = eval_grams(eval_texts)
    files = sorted(Path(batch_dir).glob("*.json"), key=lambda p: (0 if p.stem.startswith("convert") else 1, p.stem))
    seen: set[str] = set()
    kept: dict[str, list[dict]] = {}
    rejected, discarded = [], 0
    for f in files:
        b = json.loads(f.read_text(encoding="utf-8"))
        src = _source(b["generator"])
        if b["status"] != "ok":
            discarded += 1
            continue
        for i, text in enumerate(b["lines"]):
            s = b["sources"][i] if b["kind"] == "convert" else None
            meta = {"task": b["kind"], "batch": b["id"], "index": i, "input": s["text"] if s else None,
                    "input_id": s["id"] if s else None, "topic": b.get("topic"), "model": b["model"],
                    "markers": markers_in(text)}
            row = {"text": text, "source": src, "generator": b["generator"], "prompt_id": b["prompt_id"],
                   "created_at": b["created_at"], "meta": meta}
            reason = fail_types(text, meta["input"])
            n = norm(text)
            if not reason and n in eval_texts:
                reason = ["eval_match"]
            if not reason and eval_overlap(text, grams):
                reason = ["eval_overlap"]
            if not reason and n in seen:
                reason = ["duplicate"]
            if reason:
                rejected.append(dict(row, reason=reason))
                continue
            seen.add(n)
            kept.setdefault(b["generator"], []).append(row)
    out_dir = Path(out_dir)
    wiki = {g: [r for r in rows if is_wikipedia_derived(r)] for g, rows in kept.items()}
    if any(wiki.values()):
        if restricted_dir is None or Path(restricted_dir).resolve() == out_dir.resolve():
            raise ValueError("Wikipedia 由来の行は再配布しないので、リポジトリの外の restricted_dir が要る")
    out_dir.mkdir(parents=True, exist_ok=True)
    place = Counter()
    for g, rows in kept.items():
        repo_rows = [r for r in rows if not is_wikipedia_derived(r)]
        (out_dir / f"{g}.jsonl").write_text("".join(json.dumps(r, ensure_ascii=False) + "\n" for r in repo_rows),
                                            encoding="utf-8")
        place["repo"] += len(repo_rows)
        if wiki[g]:
            Path(restricted_dir).mkdir(parents=True, exist_ok=True)
            (Path(restricted_dir) / f"{g}_wiki.jsonl").write_text(
                "".join(json.dumps(r, ensure_ascii=False) + "\n" for r in wiki[g]), encoding="utf-8")
            idx = {"count": len(wiki[g]),
                   "note": "Wikipedia 文を変換した行は学習にだけ使い再配布しないため、文はリポジトリの外"
                           f"（{g}_wiki.jsonl、作業ディレクトリ）に置き、ここには索引だけを置く。",
                   "rows": [{"input_id": r["meta"]["input_id"], "input_sha256": _sha(r["meta"]["input"]),
                             "text_sha256": _sha(r["text"])} for r in wiki[g]]}
            (out_dir / f"{g}_wiki_index.json").write_text(json.dumps(idx, ensure_ascii=False, indent=0) + "\n",
                                                          encoding="utf-8")
            place["work_only"] += len(wiki[g])
    rejected_path = Path(rejected_path) if rejected_path else out_dir / "rejected.jsonl"
    rejected_path.parent.mkdir(parents=True, exist_ok=True)
    rejected_path.write_text("".join(json.dumps(r, ensure_ascii=False) + "\n" for r in rejected),
                                            encoding="utf-8")
    all_kept = [r for rows in kept.values() for r in rows]
    stats = {
        "kept": len(all_kept),
        "kept_by_generator": {g: len(v) for g, v in sorted(kept.items())},
        "kept_by_task": dict(Counter(r["meta"]["task"] for r in all_kept)),
        "kept_by_place": dict(place),
        "with_marker": sum(1 for r in all_kept if r["meta"]["markers"]),
        "rejected": dict(Counter(r["reason"][0] for r in rejected)),
        "rejected_by_generator": {g: dict(Counter(r["reason"][0] for r in rejected if r["generator"] == g))
                                  for g in sorted({r["generator"] for r in rejected})},
        "discarded_batches": discarded,
        "claude_records": sum(1 for r in all_kept if r["source"] == "claude"),
    }
    return {"stats": stats, "kept": kept}


def relay_check(ctl_url: str, token: str, *, get=None) -> dict:
    """制御サーバの /v1 中継の確認（量産の前に 1 回）: トークンなしは 401、無い道は 404、/v1/models は 200。"""
    if get is None:
        import requests

        get = requests.get
    h = {"Authorization": f"Bearer {token}"}
    got = {"no_token": get(ctl_url + "/v1/models", timeout=30).status_code,
           "unknown_path": get(ctl_url + "/v1/keihan-no-such-path", headers=h, timeout=30).status_code,
           "models": get(ctl_url + "/v1/models", headers=h, timeout=30).status_code}
    want = {"no_token": 401, "unknown_path": 404, "models": 200}
    if got != want:
        raise RuntimeError(f"relay check failed: got {got}, want {want}")
    return got
