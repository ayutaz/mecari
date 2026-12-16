# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""Task C2 Step 3（量産）を実行する。

  uv run python -m keihan_tools.gen.run_mass gate     # 試作から関門の数値と合否 → data/keihan/gen/gate.json
  uv run python -m keihan_tools.gen.run_mass plan     # 合格した生成元にバッチを均等に割り振る（作業ディレクトリに保存）
  uv run python -m keihan_tools.gen.run_mass codex    # Codex の担当分（続きから）
  uv run python -m keihan_tools.gen.run_mass open     # vast 1 台でオープンモデルの担当分（続きから）
  uv run python -m keihan_tools.gen.run_mass build    # 失敗型・評価文・重複を除いて data/keihan/gen/<generator>.jsonl
  uv run python -m keihan_tools.gen.run_mass status   # 進み具合と vast の台帳・インスタンス

Claude は文を書かない・読んで選ばない。合否は gate の数値、落とすのは規則（mass.fail_types）だけ。
"""
from __future__ import annotations

import argparse
import json
import os
import secrets
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from . import c2, mass
from .run_c2 import (ALL_GENERATORS, CPJD, GEN_DIR, GPUS, IMAGE, OFFER_FILTERS, OPEN_ORDER, ROOT, WORK, CodexCalls,
                     load_table, log, model_of, serve_args)
from .store import now_iso
from .vllm_runner import MODELS

WORK_M = WORK / "mass"
PLAN_PATH = WORK_M / "plan.json"
# B5 の Wikipedia 50,000 文（リポジトリの外。環境変数で差し替える）
WIKI = Path(os.environ.get("KEIHAN_WIKI_SENTENCES", "/root/keihan-work/silver/wiki_50k.txt"))
# D2 の評価文（このブランチのファイル。量産のときは feat/keihan-review にあった、バイト単位で同じファイルを読んだ）
EVAL_SOURCE = "data/keihan/eval/claude_eval_sentences.jsonl"
N_CONVERT, N_FREE = 4200, 1400  # 変換 75%・自由 25%。重複・失敗型で減った後に 4,000〜6,000 文を狙う
STEP3_START = 1797346800.0  # 2026-12-15 14:20 UTC（試作までの最後の台帳行より後）。この段階の支出はこれ以降の行
STEP3_CAP = 10.0  # この段階の上限（ストレージ込み）
TOTAL_CAP = 20.0  # 全体の上限
RESTRICTED_DIR = WORK  # Wikipedia 由来の行の置き場（リポジトリの外。学習にだけ使う）
# 量産時の Codex（`codex --version` と %USERPROFILE%\.codex\config.toml の model / model_reasoning_effort）
CODEX_INFO = {"cli_version": "codex-cli 0.173.0", "model": "gpt-6.1-sol", "reasoning_effort": "medium"}
GENERATOR_NAMES = {"codex": "Codex（codex exec）", "gpt-oss-120b": "gpt-oss-120b",
                   "qwen3-swallow-32b": "Qwen3 Swallow 32B", "gemma-4": "Gemma 4 31B"}


def load_pilot(out_dir: Path, generators) -> tuple[dict, dict]:
    pilot, discarded = {}, {}
    for g in generators:
        p = Path(out_dir) / "pilot" / f"{g}.jsonl"
        if p.exists():
            pilot[g] = [json.loads(x) for x in p.read_text(encoding="utf-8").splitlines() if x.strip()]
        d = Path(out_dir) / "pilot" / f"{g}.discarded.json"
        if d.exists():
            discarded[g] = json.loads(d.read_text(encoding="utf-8"))
    return pilot, discarded


def run_gate(out_dir: Path = GEN_DIR, *, generators=ALL_GENERATORS, regenerated=frozenset()) -> dict:
    """試作（pilot/*.jsonl）から関門の数値と合否を出して gate.json に保存する。"""
    pilot, discarded = load_pilot(out_dir, generators)
    stats = mass.gate(pilot, discarded, regenerated=set(regenerated))
    doc = {
        "created_at": now_iso(),
        "user_evaluated": False,
        "note": "ユーザーは確認・評価をしないと決めたため、事前に決めた機械的な関門で生成元を選ぶ（controller の判断）。",
        "thresholds": mass.GATE,
        "markers": list(mass.MARKERS),
        "copy_rule": "変換課題で、空白と句読点を除いた出力が入力の標準語文と同じなら写し",
        "pilot": {g: sorted({r["prompt_id"] for r in recs}) for g, recs in pilot.items()},
        "generators": stats,
        "passing": [g for g in generators if stats.get(g, {}).get("status") == "pass"],
        "regenerate": [g for g in generators if stats.get(g, {}).get("status") == "regenerate"],
    }
    Path(out_dir, "gate.json").write_text(json.dumps(doc, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    return doc


def step3_check(max_price: float, est_hours: float, *, ledger: Path | None = None) -> float:
    """この段階の支出＋見積もりが US$10、全体の支出＋見積もりが US$20 を超えるなら止める（ストレージ込みの単価）。"""
    from .. import vast

    ledger = ledger or vast.LEDGER
    est = max_price * est_hours
    phase = vast.cost_since(STEP3_START, ledger)
    total = vast.cost_so_far(ledger)
    if phase + est > STEP3_CAP:
        sys.exit(f"step 3: spent {phase:.2f} + estimate {est:.2f} USD exceeds the {STEP3_CAP} USD cap for this phase")
    if total + est > TOTAL_CAP:
        sys.exit(f"total: spent {total:.2f} + estimate {est:.2f} USD exceeds the {TOTAL_CAP} USD overall cap")
    return phase + est


def eval_texts(path: Path = ROOT / EVAL_SOURCE) -> set[str]:
    """D2 の評価文（読むだけ）。完全一致（空白・句読点を除く）で除外する。"""
    out = Path(path).read_text(encoding="utf-8")
    return {mass.norm(json.loads(x)["text"]) for x in out.splitlines() if x.strip()}


def make_plan(generators: list[str], sources: list[dict], *, n_free: int = N_FREE, path: Path = PLAN_PATH) -> list[dict]:
    """計画を作って保存。既にあって違う計画になるなら止める（途中から続けるときに割り振りを変えない）。"""
    p = mass.plan(sources, n_free=n_free, generators=generators)
    path = Path(path)
    if path.exists():
        old = json.loads(path.read_text(encoding="utf-8"))
        if old != p:
            raise RuntimeError(f"{path} exists with a different plan; move it away to re-plan")
        return old
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(p, ensure_ascii=False), encoding="utf-8")
    return p


def rules_and_pairs(cpjd: Path = CPJD) -> tuple[list[dict], list[dict]]:
    """量産の指示文に入れる規則表（Codex の表のうち検査を通った 51 件）と見本の対（CPJD の大阪話者）。"""
    return load_table(GEN_DIR, "codex"), c2.load_osaka_pairs(cpjd)


def run_codex_mass(plan: list[dict], *, complete=None, work: Path = WORK_M, rules=None, pairs=None, workers: int = 3) -> int:
    """Codex の担当バッチを（まだ無いものだけ）書かせる。返り値は今回処理したバッチ数。"""
    if rules is None or pairs is None:
        rules, pairs = rules_and_pairs()
    complete = complete or CodexCalls(WORK / "codex_calls.jsonl")
    todo = mass.pending(plan, "codex", work)
    log(f"codex: {len(todo)} batches to run")

    def one(b):
        try:
            r = mass.run_batch(b, complete, mass.prompt(b, rules, pairs), work=work, model=model_of("codex"))
            log(f"codex {b['id']}: {r['status']} {r['attempts']}")
        except Exception as e:  # 1 バッチの失敗で止めない（結果ファイルを作らないので次回また試す）
            log(f"codex {b['id']}: error {e!r}")

    map_batches(one, todo, workers=workers)
    return len(todo)


def map_batches(fn, items: list, *, workers: int) -> list:
    """ex.map と同じ結果。ただし例外（BudgetExceeded・Ctrl-C・SIGTERM）で止まったときは待ち行列の仕事を取り消し、
    実行中の仕事を待たずに抜ける（vast の session がすぐ後始末に進めるように）。"""
    ex = ThreadPoolExecutor(max_workers=workers)
    try:
        out = list(ex.map(fn, items))
    except BaseException:
        ex.shutdown(wait=False, cancel_futures=True)
        raise
    ex.shutdown(wait=True)
    return out


def run_open_mass(plan: list[dict], generators: list[str], *, max_price: float, est_hours: float, client=None,
                  session_fn=None, remote_factory=None, chat_fn=None, relay_fn=None, wait_endpoint_fn=None,
                  work: Path = WORK_M, rules=None, pairs=None, poll: float = 15.0, workers: int = 8,
                  exclude_machines: list[int] | None = None, boot_wait: float = 1800.0) -> dict:
    """vast 1 台で、合格したオープンモデルを順に配信して担当バッチを書かせる。最初のモデルが起動したら、
    量産の前に /v1 中継を 1 回確かめる（401・404・200）。終わればすぐ破棄（session を抜ける）。"""
    from .. import vast
    from .remote import Remote, ServeFailed, create_opts
    from .vllm_runner import chat

    if rules is None or pairs is None:
        rules, pairs = rules_and_pairs()
    gens = [g for g in OPEN_ORDER if g in generators]
    todo = {g: mass.pending(plan, g, work) for g in gens}
    gens = [g for g in gens if todo[g]]
    res = {"done": {}, "failed": {}, "instance": None, "relay": None}
    if not gens:
        log("open: nothing to do")
        return res
    client = client or vast.VastClient()
    session_fn = session_fn or vast.session
    remote_factory = remote_factory or Remote
    chat_fn = chat_fn or chat
    relay_fn = relay_fn or mass.relay_check
    wait_endpoint_fn = wait_endpoint_fn or vast.wait_endpoint
    token = secrets.token_urlsafe(24)
    filters = dict(OFFER_FILTERS)
    if exclude_machines:
        filters["machine_id"] = {"notin": list(exclude_machines)}
    log(f"open: {', '.join(f'{g}={len(todo[g])}' for g in gens)} batches; max {max_price}/h, est {est_hours} h")
    with session_fn(GPUS, IMAGE, max_price, client=client, est_hours=est_hours, offer_filters=filters,
                    create_opts=create_opts(token, [MODELS[g] for g in gens])) as inst:
        res["instance"] = {"id": inst.id, "dph": inst.dph}
        log(f"instance {inst.id} dph={inst.dph}")
        ctl = wait_endpoint_fn(client, inst, [8001], poll=poll, max_wait=boot_wait)[8001]
        r = remote_factory(ctl, ctl, token, deadline_at=inst.deadline_at)
        r.wait_up(poll=poll, max_wait=900)
        r.wait_preflight(poll=poll, max_wait=900)
        for g in gens:
            used = None
            for args in serve_args(g):
                log(f"serve {g} {args}")
                r.serve(MODELS[g], args)
                try:
                    r.wait_ready(MODELS[g], poll=poll, max_wait=2700)
                    used = args
                    break
                except (ServeFailed, TimeoutError) as e:
                    log(f"serve failed: {str(e)[-500:]}")
            if used is None:
                res["failed"][g] = "all serve args failed"
                continue
            if res["relay"] is None:
                res["relay"] = relay_fn(ctl, token)  # 失敗なら例外で止める（破棄される）
                log(f"relay check ok: {res['relay']}")

            def complete(text, g=g):
                return chat_fn(ctl, MODELS[g], text, deadline_at=inst.deadline_at, api_key=token, timeout=900)

            def one(b, g=g, complete=complete):
                try:
                    out = mass.run_batch(b, complete, mass.prompt(b, rules, pairs), work=work, model=MODELS[g])
                    return out["status"]
                except vast.BudgetExceeded:
                    raise
                except Exception as e:
                    log(f"{g} {b['id']}: error {e!r}")
                    return "error"

            for attempt in range(2):  # エラーで残ったバッチを同じ配信中にもう 1 回
                left = mass.pending(plan, g, work)
                if not left:
                    break
                st = map_batches(one, left, workers=workers)
                log(f"{g}: pass {attempt + 1}: {len(left)} batches, ok={st.count('ok')} "
                    f"discarded={st.count('discarded')} error={st.count('error')}")
            res["done"][g] = len(todo[g]) - len(mass.pending(plan, g, work))
    log(f"session closed; cost so far {vast.cost_so_far():.4f} USD")
    return res


def build_outputs(*, work: Path = WORK_M, gen_dir: Path = GEN_DIR, eval_set: set[str] | None = None,
                  restricted_dir: Path = RESTRICTED_DIR) -> dict:
    """バッチ結果をまとめて data/keihan/gen/<generator>.jsonl に。落とした文は作業ディレクトリに置く（学習に入れない）。
    Wikipedia 文を変換した行は restricted_dir（作業ディレクトリ）に置き、リポジトリには索引だけ。"""
    eval_set = eval_texts() if eval_set is None else eval_set
    res = mass.build(Path(work) / "batches", gen_dir, eval_texts=eval_set, rejected_path=Path(work) / "rejected.jsonl",
                     restricted_dir=restricted_dir)
    files = {}
    for g, rows in res["kept"].items():
        files[f"{g}.jsonl"] = {"count": sum(1 for r in rows if not mass.is_wikipedia_derived(r)), "generator": g,
                               "source": rows[0]["source"],
                               "models": sorted({r["meta"]["model"] for r in rows}),
                               "prompt_ids": sorted({r["prompt_id"] for r in rows})}
    gens = sorted(res["kept"])
    generators = {}
    for g in gens:
        info = {"name": GENERATOR_NAMES.get(g, g), "models": sorted({r["meta"]["model"] for r in res["kept"][g]})}
        if g == "codex":
            info.update(CODEX_INFO)
        generators[g] = info
    names = "・".join(GENERATOR_NAMES.get(g, g) for g in gens)
    man = {
        "created_at": now_iso(),
        "statement": f"これらの文はすべて {names} の出力で、Claude の出力ではない。Claude は指示文とコードだけを書き、"
                     "文を書いたり読んで選んだりしていない。落とす処理は規則（keihan_tools.gen.mass.fail_types）・"
                     "評価文との完全一致と 10 字以上の部分一致・重複だけ。",
        "generators": generators,
        "claude_records": res["stats"]["claude_records"],
        "files": files,
        "rules_table": "rules/codex.json（機械的な検査を通った 51 件）",
        "work_only": {f"{g}_wiki.jsonl": {"count": sum(1 for r in rows if mass.is_wikipedia_derived(r)),
                                          "dir": str(restricted_dir), "index": f"{g}_wiki_index.json"}
                      for g, rows in res["kept"].items() if any(mass.is_wikipedia_derived(r) for r in rows)},
        "eval_excluded_from": EVAL_SOURCE,
        "stats": res["stats"],
    }
    Path(gen_dir, "mass_manifest.json").write_text(json.dumps(man, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    return res


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=["gate", "plan", "codex", "open", "build", "status"])
    ap.add_argument("--max-price", type=float, default=1.5)
    ap.add_argument("--est-hours", type=float, default=3.5)
    ap.add_argument("--workers", type=int, default=8)
    ap.add_argument("--exclude-machines", type=int, nargs="*", default=[])
    a = ap.parse_args(argv)
    if a.cmd == "gate":
        print(json.dumps(run_gate(), ensure_ascii=False, indent=1))
    elif a.cmd == "plan":
        gate = json.loads((GEN_DIR / "gate.json").read_text(encoding="utf-8"))
        if gate["regenerate"]:
            sys.exit(f"regenerate first: {gate['regenerate']}")
        ev = eval_texts()
        srcs = mass.conversion_sources(CPJD, WIKI, n_total=N_CONVERT, exclude=ev)
        p = make_plan(gate["passing"], srcs)
        by = {}
        for b in p:
            by.setdefault(b["generator"], [0, 0])[0 if b["kind"] == "convert" else 1] += b["n"]
        print(json.dumps({"batches": len(p), "per_generator_convert_free": by}, ensure_ascii=False))
    elif a.cmd == "codex":
        run_codex_mass(json.loads(PLAN_PATH.read_text(encoding="utf-8")))
    elif a.cmd == "open":
        step3_check(a.max_price, a.est_hours)
        p = json.loads(PLAN_PATH.read_text(encoding="utf-8"))
        res = run_open_mass(p, sorted({b["generator"] for b in p}), max_price=a.max_price, est_hours=a.est_hours,
                            workers=a.workers, exclude_machines=a.exclude_machines)
        print(json.dumps(res, ensure_ascii=False, indent=1))
    elif a.cmd == "build":
        print(json.dumps(build_outputs()["stats"], ensure_ascii=False, indent=1))
    elif a.cmd == "status":
        from .. import vast

        p = json.loads(PLAN_PATH.read_text(encoding="utf-8")) if PLAN_PATH.exists() else []
        for g in sorted({b["generator"] for b in p}):
            mine = [b for b in p if b["generator"] == g]
            print(g, "done", len(mine) - len(mass.pending(p, g, WORK_M)), "/", len(mine))
        print("cost_so_far", vast.cost_so_far(), "step3", vast.cost_since(STEP3_START))
        print("instances", [(i.get("id"), i.get("actual_status")) for i in vast.VastClient().list_instances()])


if __name__ == "__main__":
    main()
