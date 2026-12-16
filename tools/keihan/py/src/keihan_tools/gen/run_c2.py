# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""Task C2 の Step 1・2 を実行する（規則表 → 試作 → 確認項目）。

  uv run python -m keihan_tools.gen.run_c2 codex-rules   # Codex の規則表
  uv run python -m keihan_tools.gen.run_c2 codex-pilot   # Codex の試作（Codex の規則表を使う）
  uv run python -m keihan_tools.gen.run_c2 open          # vast 1 台で gpt-oss の規則表と 3 モデルの試作
  uv run python -m keihan_tools.gen.run_c2 review        # 確認項目と生成元の対応表
  uv run python -m keihan_tools.gen.run_c2 status        # 台帳の累計とインスタンス一覧
  uv run python -m keihan_tools.gen.run_c2 tally --results review_results.json   # 生成元ごとの自然率

Claude はここで文や規則を書かない・選ばない。出力は整形（clean_lines）だけして全件保存する。
"""
from __future__ import annotations

import argparse
import json
import os
import secrets
import shutil
import sys
import time
from pathlib import Path

from . import c2
from .store import GenRecord, append, now_iso
from .vllm_runner import MODELS

ROOT = Path(__file__).resolve().parents[6]  # クローンのルート
GEN_DIR = ROOT / "data/keihan/gen"
# リポジトリの外の作業ディレクトリと CPJD（環境変数で差し替える。既定は作業用の場所で、個人の情報は含まない）
WORK = Path(os.environ.get("KEIHAN_C2_WORK", "/root/keihan-work/c2"))
CPJD = Path(os.environ.get("KEIHAN_CPJD_DIR", "/root/keihan-work/cpjd/raw/ex/cpjd_text-only_ver1"))
# 確認ページ（D1）。このブランチの tools/keihan/review。人による評価はしないので、項目は作ったが判定されていない
REVIEW_DIR = ROOT / "tools/keihan/review"
REVIEW_NAME = "c2_review_items.jsonl"
KEY_PATH = WORK / "c2_review_key.json"
OPEN_ORDER = ["gpt-oss-120b", "qwen3-swallow-32b", "gemma-4"]
ALL_GENERATORS = ["codex"] + OPEN_ORDER
RULES_ID = "c2-rules-v1"
# v2（修正ラウンド 1）: 標準語と大阪弁が同じ CPJD の対を見本から除外し、規則表は機械的な検査を通ったものだけ。
# v1 の試作（pilot/*.jsonl）はそのまま残す（v1 の指示文には検査で落ちる Codex の規則 13・49 が入っている。記録のみでやり直さない。見本 8 件のうち同一の対が
# 変換で 2 件（M003-003, M003-133）、自由作文で 1 件（M003-161）入っていた）。
PILOT_IDS = {"convert": "c2-pilot-convert-v2", "free": "c2-pilot-free-v2"}
N_CONVERT, N_FREE = 7, 3

# vast: gpt-oss-120b が 1 枚に載る 80GB 級。A100 は vLLM の gpt-oss レシピで単体 GPU 対応（Marlin MXFP4）。
GPUS = ["A100 PCIE", "A100 SXM4", "A100X", "H100 PCIE", "H100 SXM", "H100 NVL"]
IMAGE = "vllm/vllm-openai:v0.32.0-cu129"  # Gemma 4 は vLLM >= 0.19.1 が必要
OFFER_FILTERS = {
    "gpu_ram": {"gte": 79000}, "num_gpus": {"eq": 1}, "disk_space": {"gte": 260}, "inet_down": {"gte": 1000},
    "cuda_max_good": {"gte": 12.9}, "direct_port_count": {"gte": 4}, "reliability2": {"gte": 0.98},
}
# 試作の指示文は約 5k トークン（3 モデルのトークナイザで実測 4.5k〜5.5k）。思考の分も含めて 16k にする。
_BASE = {
    "gpt-oss-120b": ["--max-model-len", "16384", "--gpu-memory-utilization", "0.92"],
    "qwen3-swallow-32b": ["--max-model-len", "16384", "--gpu-memory-utilization", "0.95"],
    "gemma-4": ["--max-model-len", "16384", "--gpu-memory-utilization", "0.95"],
}
_REASONING = {"gpt-oss-120b": "openai_gptoss", "qwen3-swallow-32b": "qwen3", "gemma-4": "gemma4"}


def serve_args(generator: str) -> list[list[str]]:
    """起動に失敗したら次を試す（推奨設定 → eager → 最小）。"""
    base = _BASE[generator]
    full = base + ["--reasoning-parser", _REASONING[generator]]
    if generator == "gemma-4":
        full += ["--limit-mm-per-prompt", '{"image": 0}']
    return [full, full + ["--enforce-eager"], base + ["--enforce-eager"]]


def log(*a):
    print(time.strftime("%H:%M:%S"), *a, flush=True)


def source_of(generator: str) -> str:
    return "codex" if generator == "codex" else "open-llm"


def model_of(generator: str) -> str:
    return MODELS.get(generator, "codex exec")


def _save_raw(raw_dir: Path, name: str, raw: str) -> None:
    raw_dir.mkdir(parents=True, exist_ok=True)
    (raw_dir / name).write_text(raw, encoding="utf-8")


def make_rules(generator: str, complete, *, out_dir: Path = GEN_DIR, raw_dir: Path = WORK / "raw", tries: int = 2) -> dict:
    """規則表を書かせて rules/<generator>.json に保存。JSON にならなければ tries 回まで呼び直す。"""
    prompt = c2.rules_prompt()
    rules, err, calls = None, None, 0
    for attempt in range(1, tries + 1):
        calls += 1
        raw = complete(prompt)
        _save_raw(raw_dir, f"rules-{generator}-{attempt}.txt", raw)
        try:
            rules = c2.parse_rules(raw)
            err = None
            break
        except (ValueError, json.JSONDecodeError) as e:
            err = repr(e)
            log(f"rules {generator}: attempt {attempt} not parseable: {err}")
    doc = {"generator": generator, "source": source_of(generator), "model": model_of(generator),
           "prompt_id": RULES_ID, "created_at": now_iso(), "calls": calls, "prompt": prompt,
           "rules": rules or [], "parse_error": err}
    kept, dropped = c2.check_rules(doc["rules"])  # 機械的な検査。元の rules は変えずに結果だけ記録する
    doc["check"] = {"kept": kept, "dropped": dropped}
    if rules is None:
        doc["raw"] = raw
    p = Path(out_dir) / "rules" / f"{generator}.json"
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(json.dumps(doc, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    log(f"rules {generator}: {len(doc['rules'])} rules ({len(dropped)} dropped by check) -> {p}")
    return doc


def load_rules_doc(out_dir: Path = GEN_DIR, generator: str = "codex") -> dict:
    doc = json.loads((Path(out_dir) / "rules" / f"{generator}.json").read_text(encoding="utf-8"))
    if not doc["rules"]:
        raise RuntimeError(f"rules/{generator}.json has no parsed rules")
    return doc


def load_table_indexed(out_dir: Path = GEN_DIR, generator: str = "codex") -> list[tuple[int, dict]]:
    """機械的な検査を通った規則だけを (元の番号, 規則) で返す。検査結果はその場で計算し直す。"""
    doc = load_rules_doc(out_dir, generator)
    kept, _ = c2.check_rules(doc["rules"])
    return [(i, doc["rules"][i]) for i in kept]


def load_table(out_dir: Path = GEN_DIR, generator: str = "codex") -> list[dict]:
    """試作の指示文に埋め込む規則表（検査を通ったものだけ）。"""
    return [r for _, r in load_table_indexed(out_dir, generator)]


def pilot_prompts(rules: list[dict], cpjd: Path = CPJD) -> dict:
    """全生成元で同じ指示文。見本は呼び出し（課題）ごとに入れ替える。"""
    pairs = c2.load_osaka_pairs(cpjd)
    sources = c2.pick_sources(cpjd, k=N_CONVERT)
    conv_ex = c2.pick_examples(pairs, PILOT_IDS["convert"])
    free_ex = c2.pick_examples(pairs, PILOT_IDS["free"])
    return {
        "convert": {"id": PILOT_IDS["convert"], "n": len(sources), "sources": sources, "examples": [e["id"] for e in conv_ex],
                    "text": c2.pilot_prompt("convert", rules, conv_ex, sources=[s["text"] for s in sources])},
        "free": {"id": PILOT_IDS["free"], "n": N_FREE, "sources": None, "examples": [e["id"] for e in free_ex],
                 "text": c2.pilot_prompt("free", rules, free_ex, n=N_FREE)},
    }


def save_prompts(prompts: dict, out_dir: Path = GEN_DIR) -> None:
    d = Path(out_dir) / "pilot" / "prompts"
    d.mkdir(parents=True, exist_ok=True)
    for task, p in prompts.items():
        f = d / f"{p['id']}.txt"
        if f.exists() and f.read_text(encoding="utf-8") != p["text"]:
            raise RuntimeError(f"{f} differs from the current prompt: all generators must get the same instruction")
        f.write_text(p["text"], encoding="utf-8")
        meta = {k: v for k, v in p.items() if k != "text"}
        (d / f"{p['id']}.json").write_text(json.dumps(meta, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")


def run_pilot(generator: str, complete, prompts: dict, *, out_dir: Path = GEN_DIR, raw_dir: Path = WORK / "raw") -> list[GenRecord]:
    """試作を書かせて pilot/<generator>.jsonl に全件保存（整形のみ、選別なし）。
    返ってきた行数が指示と違う課題は、行の対応が取れないので課題ごと捨てる（生の出力は raw に残し、
    捨てたことを pilot/<generator>.discarded.json に記録）。"""
    recs: list[GenRecord] = []
    discarded = []
    for task in ("convert", "free"):
        p = prompts[task]
        raw = complete(p["text"])
        _save_raw(raw_dir, f"pilot-{generator}-{task}.txt", raw)
        lines = c2.clean_lines(raw)
        if len(lines) != p["n"]:
            log(f"pilot {generator} {task}: expected {p['n']} lines, got {len(lines)} (batch discarded)")
            discarded.append({"task": task, "expected": p["n"], "returned": len(lines)})
            continue
        ts = now_iso()
        for i, ln in enumerate(lines):
            src = p["sources"][i] if p["sources"] else None
            meta = {"task": task, "index": i, "input": src["text"] if src else None,
                    "input_id": src["id"] if src else None, "model": model_of(generator), "lines_returned": len(lines)}
            recs.append(GenRecord(ln, source_of(generator), generator, p["id"], ts, meta))
    path = Path(out_dir) / "pilot" / f"{generator}.jsonl"
    if path.exists():
        path.unlink()
    append(recs, path)
    dpath = path.with_name(f"{generator}.discarded.json")
    if discarded:
        dpath.write_text(json.dumps(discarded, ensure_ascii=False) + "\n", encoding="utf-8")
    elif dpath.exists():
        dpath.unlink()
    log(f"pilot {generator}: {len(recs)} sentences -> {path}")
    return recs


# ---- 実行 ----

class CodexCalls:
    def __init__(self, path: Path = WORK / "codex_calls.jsonl"):
        self.path = path

    def __call__(self, text: str) -> str:
        from .codex_runner import run_codex

        t0 = time.time()
        ok = False
        try:
            out = run_codex(text, timeout=1800)
            ok = True
            return out
        finally:
            self.path.parent.mkdir(parents=True, exist_ok=True)
            with self.path.open("a", encoding="utf-8") as f:
                f.write(json.dumps({"ts": now_iso(), "ok": ok, "seconds": round(time.time() - t0, 1)}) + "\n")


def run_open(*, max_price: float, est_hours: float, client=None, session_fn=None, remote_factory=None, chat_fn=None,
             wait_endpoint_fn=None, out_dir: Path = GEN_DIR, raw_dir: Path = WORK / "raw", cpjd: Path = CPJD,
             poll: float = 15.0, exclude_machines: list[int] | None = None, boot_wait: float = 1800.0) -> dict:
    """vast 1 台で、gpt-oss-120b（規則表＋試作）→ Qwen3 Swallow → Gemma 4（試作）を順に vLLM で動かす。"""
    from .. import vast
    from .remote import Remote, ServeFailed, create_opts
    from .vllm_runner import chat

    client = client or vast.VastClient()
    session_fn = session_fn or vast.session
    remote_factory = remote_factory or Remote
    chat_fn = chat_fn or chat
    wait_endpoint_fn = wait_endpoint_fn or vast.wait_endpoint
    prompts = pilot_prompts(load_table(out_dir), cpjd)
    save_prompts(prompts, out_dir)
    token = secrets.token_urlsafe(24)
    result = {"served": {}, "failed": {}, "instance": None}
    log(f"vast: cost so far {vast.cost_so_far():.4f} USD; launching (max {max_price}/h, est {est_hours} h)")
    filters = dict(OFFER_FILTERS)
    if exclude_machines:  # 以前にイメージ取得などで失敗したホスト
        filters["machine_id"] = {"notin": list(exclude_machines)}
    with session_fn(GPUS, IMAGE, max_price, client=client, est_hours=est_hours, offer_filters=filters,
                    create_opts=create_opts(token, [MODELS[g] for g in OPEN_ORDER])) as inst:
        result["instance"] = {"id": inst.id, "dph": inst.dph}
        log(f"instance {inst.id} dph={inst.dph} deadline in {(inst.deadline_at - time.time()) / 60:.0f} min")
        # 公開するのは制御サーバのポートだけ。vLLM（127.0.0.1）へは制御サーバの /v1/ 中継で届く
        urls = wait_endpoint_fn(client, inst, [8001], poll=poll, max_wait=boot_wait)
        ctl = urls[8001]
        log(f"endpoint ready: ctl={ctl}")
        r = remote_factory(ctl, ctl, token, deadline_at=inst.deadline_at)
        st = r.wait_up(poll=poll, max_wait=900)  # onstart が動かなければ 15 分で諦める
        log("control server up:", json.dumps(st.get("diag"), ensure_ascii=False))
        st = r.wait_preflight(poll=poll, max_wait=900)  # vLLM が import できなければここで止める（破棄される）
        log("preflight ok; fixes:", st.get("fixes"))
        result["fixes"] = st.get("fixes")
        last = [None]

        def show(s):
            key = (s.get("model"), s.get("phase"), json.dumps(s.get("downloads"), sort_keys=True))
            if key != last[0]:
                last[0] = key
                log("status:", s.get("model"), s.get("phase"), s.get("downloads"))

        for g in OPEN_ORDER:
            used = None
            for args in serve_args(g):
                log(f"serve {g} {args}")
                r.serve(MODELS[g], args)
                try:
                    r.wait_ready(MODELS[g], poll=poll, on_status=show, max_wait=2700)  # DL＋読み込みで 45 分まで
                    used = args
                    break
                except (ServeFailed, TimeoutError) as e:
                    log(f"serve failed: {e}")
            if used is None:
                result["failed"][g] = "all serve args failed"
                continue
            result["served"][g] = used

            def complete(text, g=g):
                return chat_fn(ctl, MODELS[g], text, deadline_at=inst.deadline_at, api_key=token, timeout=900)

            try:
                if g == "gpt-oss-120b":
                    make_rules(g, complete, out_dir=out_dir, raw_dir=raw_dir)
                run_pilot(g, complete, prompts, out_dir=out_dir, raw_dir=raw_dir)
            except vast.BudgetExceeded:
                raise
            except Exception as e:  # 1 モデルの失敗で他を止めない
                result["failed"][g] = repr(e)
                log(f"generation failed for {g}: {e!r}")
    log(f"session closed; cost so far {vast.cost_so_far():.4f} USD")
    return result


def build_review(*, out_dir: Path = GEN_DIR, review_dir: Path = REVIEW_DIR, key_path: Path = KEY_PATH) -> list[dict]:
    rules = load_rules_doc(out_dir)["rules"]  # 元の番号のまま渡す（review_items が検査を通ったものから選ぶ）
    pilot = {}
    for g in ALL_GENERATORS:
        p = Path(out_dir) / "pilot" / f"{g}.jsonl"
        if p.exists():
            pilot[g] = [json.loads(ln) for ln in p.read_text(encoding="utf-8").splitlines() if ln.strip()]
    key: dict = {}
    items = c2.review_items(rules, pilot, key_out=key)
    c2.write_key(key_path, key, review_dir)
    dst = Path(out_dir) / "review" / REVIEW_NAME
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_text("".join(json.dumps(i, ensure_ascii=False) + "\n" for i in items), encoding="utf-8")
    if Path(review_dir).is_dir():
        shutil.copyfile(dst, Path(review_dir) / REVIEW_NAME)
    log(f"review: {len(items)} items -> {dst} (and {review_dir}); key -> {key_path}")
    return items


def tally(results_path: Path, key_path: Path = KEY_PATH) -> dict:
    """確認ページの結果（review_results.json）と対応表から、生成元ごとの自然率を出す。"""
    results = json.loads(Path(results_path).read_text(encoding="utf-8"))
    key = json.loads(Path(key_path).read_text(encoding="utf-8"))
    return c2.aggregate(results, key)


PHASE_CAP = 6.0
PHASE_START = 1797292800.0  # 2026-12-15 00:00 UTC。Task C2 の段階（Step 1〜2）の支出はこれ以降の台帳行で数える


def phase_check(max_price: float, est_hours: float, *, cap: float = PHASE_CAP, phase_start: float = PHASE_START,
                ledger: Path | None = None) -> float:
    """段階の上限: この段階で既に使った額（台帳）＋今回の見積もり（実効単価 × 時間）が cap を超えるなら止める。"""
    from .. import vast

    spent = vast.cost_since(phase_start, ledger or vast.LEDGER)
    est = max_price * est_hours
    if spent + est > cap:
        sys.exit(f"spent {spent:.2f} + estimate {est:.2f} = {spent + est:.2f} USD exceeds the {cap} USD cap for this phase")
    return spent + est


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=["codex-rules", "codex-pilot", "open", "review", "status", "tally"])
    ap.add_argument("--results", type=Path)
    ap.add_argument("--key", type=Path, default=KEY_PATH)
    ap.add_argument("--max-price", type=float, default=1.5)  # ストレージ込みの実効単価の上限
    ap.add_argument("--est-hours", type=float, default=2.5)
    ap.add_argument("--exclude-machines", type=int, nargs="*", default=[])
    a = ap.parse_args(argv)
    if a.cmd == "codex-rules":
        make_rules("codex", CodexCalls())
    elif a.cmd == "codex-pilot":
        prompts = pilot_prompts(load_table())
        save_prompts(prompts)
        run_pilot("codex", CodexCalls(), prompts)
    elif a.cmd == "open":
        phase_check(a.max_price, a.est_hours)  # --max-price はストレージ込みの実効単価の上限
        res = run_open(max_price=a.max_price, est_hours=a.est_hours, exclude_machines=a.exclude_machines)
        print(json.dumps(res, ensure_ascii=False, indent=1))
    elif a.cmd == "review":
        build_review()
    elif a.cmd == "tally":
        if a.results is None:
            sys.exit("--results review_results.json is required")
        for g, v in sorted(tally(a.results, a.key).items()):
            rate = "-" if v["rate"] is None else f"{v['rate']:.0%}"
            print(f"{g}\t自然 {v['natural']} / 判定 {v['judged']}\t{rate}")
    elif a.cmd == "status":
        from .. import vast

        print("cost_so_far", vast.cost_so_far())
        print("instances", [(i.get("id"), i.get("label"), i.get("actual_status")) for i in vast.VastClient().list_instances()])


if __name__ == "__main__":
    main()
