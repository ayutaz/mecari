# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""Task C2: 変換規則表と試作のプロンプト、出力の機械的な整形、内容を見ない抽出、確認項目。

ここに書くのは指示文とコードだけ。規則・例文・生成文の中身は Codex / オープンモデル / CPJD から来る。
抽出はすべて固定シード（SEED）の乱数か長さだけによる（内容で選ばない）。
"""
from __future__ import annotations

import csv
import json
import random
import re
from pathlib import Path

SEED = 20261215

# 言語処理学会 第32回年次大会 C1-10（三森・藤田・水本, SB Intuitions, CC BY 4.0）付録 A
# 「方言翻訳規則生成プロンプト」の「〇〇弁」に「大阪弁」を入れたもの。末尾の「# 追加の指定」だけが
# 本プロジェクトの指定（設計: 大阪市内・現代口語、仮名ベース、否定形 へん／ひん の分布、禁止リスト）。
RULES_PROMPT = """あなたはプロの大阪弁 → 標準語翻訳者です．
大阪弁について，指定された以下の項目の標準語 → 大阪弁の変換ルールを作成し，JSON 形式で出力してください．大阪弁以外の方言との混同は避けてください．指定の方言では変化の起こらない項目は飛ばしてください．

# 制約
• 固有名詞，数字，専門用語は絶対に変更しないこと
• 階層構造は作らず，フラットなリストにすること
• 値がない場合は出力しないこと

# 項目キーワード
断定, 否定, 説明, 接続, 質問, 情報提示, 同意・共感, 依頼, 丁寧依頼, 終助詞・語尾・語頭, 推量・確認, 念押し・通知, 相手への確認・軽い反駁, 説明・理由, 念押し・感嘆, 文法・機能表現, 五段活用, 一段活用, サ変, 可能否定, 過去否定, 丁寧否定, 説明・理由の終止, 過去説明, 断定・推量・質問, 接続（順接・逆接・添加）, 依頼・勧誘, 否定依頼, 禁止・許可・義務, 存在・尊敬（おる／～はる）, 進行・状態, 語彙（代表的な置換・意味拡張）, 人称表現, 格助詞の変換, 形容詞の活用, 音韻変化, その他特別な方言表現

# 追加の指定
• 対象は大阪市内で話される現代の口語（日常会話の話し言葉）の大阪弁とすること
• 変換ルールは仮名ベースで書くこと（活用語尾・助詞・語形を，ひらがなの置き換えとして示す）
• 否定形の「へん」と「ひん」の分布（どの動詞・活用の種類や語でどちらの形になるか）を必ず含めること
• テレビ風に「やで」を多用する言い方，商人ことば（「まんねん」「でっせ」など），京都の「どす」，神戸の「～とう」は含めないこと

# 出力形式 (JSON)
解説は不要．以下のキーを持つオブジェクトの配列のみを出力せよ．
key: 項目キーワード
rule: 具体的な変換ルールや特徴
sample: 標準語 → 方言の変換例（短い文で）
"""

PILOT_HEADER = """あなたは大阪市内で生まれ育った話者です。大阪市内の現代の口語（日常会話の話し言葉）の大阪弁で書いてください。

# 守ること
- 大阪市内で今ふだん話されている言い方にする。
- 1 文は 8〜25 モーラ（拍）程度にする。
- 次は使わない: テレビ風に「やで」を多用すること、「まんねん」「でっせ」などの商人ことば、京都の「どす」、神戸の「〜とう」。
- 漢字かな交じりで書く。"""

CONVERT_TASK = (
    "# 課題\n次の {n} 文の標準語を、それぞれ大阪弁に変換してください。意味は変えないでください。"
    "出力は入力と同じ順に 1 行に 1 文とし、番号・記号・説明は付けないでください。\n\n{sources}"
)
FREE_TASK = (
    "# 課題\n大阪弁らしい構文（文末の や／ねん／やん、否定の へん／ひん、はる など）を使った文を、"
    "日常のいろいろな話題で {n} 文書いてください。出力は 1 行に 1 文とし、番号・記号・説明は付けないでください。"
)

_LINE = re.compile(r"^(\d+):\s?(.*)$")


def _read_numbered(path: Path) -> dict[str, str]:
    out = {}
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        m = _LINE.match(line.strip())
        if m:
            out[m.group(1)] = m.group(2).strip()
    return out


def osaka_speaker(cpjd_dir: Path) -> tuple[str, str]:
    """speaker-info.csv から大阪弁話者と、その対訳の標準語ファイル名を返す。"""
    with (Path(cpjd_dir) / "speaker-info.csv").open(encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if row["dialect"] == "oosaka-ben":
                return row["speaker"], row["parallel-common"]
    raise ValueError("no oosaka-ben speaker in speaker-info.csv")


def load_osaka_pairs(cpjd_dir: Path) -> list[dict]:
    """CPJD の大阪弁話者の書き起こしと標準語文を番号で対にする（全件。選ばない）。"""
    spk, common = osaka_speaker(cpjd_dir)
    std = _read_numbered(Path(cpjd_dir) / common)
    dia = _read_numbered(Path(cpjd_dir) / spk / "transcript.txt")
    return [{"id": f"{spk}-{n}", "standard": std[n], "dialect": dia[n]} for n in sorted(dia) if n in std]


def pick_examples(pairs: list[dict], call_id: str, *, k: int = 8, seed: int = SEED) -> list[dict]:
    """呼び出しごとに入れ替える見本。同じ call_id なら全生成元で同じ見本になる。
    標準語と大阪弁が同じ文の対は見本にならないので除く（機械的な条件。修正ラウンド 1 から）。"""
    pool = [p for p in pairs if p["standard"].strip() != p["dialect"].strip()]
    return random.Random(f"{seed}:{call_id}").sample(pool, min(k, len(pool)))


def pick_sources(cpjd_dir: Path, *, k: int = 7, min_chars: int = 8, max_chars: int = 20, seed: int = SEED) -> list[dict]:
    """変換課題の標準語文: 大阪弁話者が読んでいない方の CPJD 標準語セットから、文字数だけで絞り固定シードで抽出。"""
    _, used = osaka_speaker(cpjd_dir)
    other = "common_set1.txt" if used == "common_set2.txt" else "common_set2.txt"
    lines = _read_numbered(Path(cpjd_dir) / other)
    pool = [{"id": f"{other.split('.')[0]}-{n}", "text": t} for n, t in sorted(lines.items())
            if min_chars <= len(t) <= max_chars]
    got = random.Random(f"{seed}:sources").sample(pool, min(k, len(pool)))
    return sorted(got, key=lambda s: s["id"])


def rules_prompt() -> str:
    return RULES_PROMPT


def _strip_fences(raw: str) -> str:
    return re.sub(r"```[a-zA-Z]*", "", raw)


def parse_rules(raw: str) -> list[dict]:
    """モデル出力から JSON 配列を取り出す（コードフェンス・前後の文は無視）。key と rule は必須。"""
    t = _strip_fences(raw)
    i, j = t.find("["), t.rfind("]")
    if i < 0 or j <= i:
        raise ValueError("no JSON array in output")
    data = json.loads(t[i: j + 1])
    if not isinstance(data, list) or not data:
        raise ValueError("rules must be a non-empty JSON array")
    for n, r in enumerate(data):
        if not isinstance(r, dict) or not isinstance(r.get("key"), str) or not isinstance(r.get("rule"), str):
            raise ValueError(f"rule {n} lacks key/rule: {r!r}"[:200])
    return data


def sample_rule_indices(n: int, *, k: int = 10, seed: int = SEED) -> list[int]:
    """ユーザー確認に回す規則の番号。内容を見ず、固定シードの乱数だけで決める。"""
    return sorted(random.Random(f"{seed}:rules").sample(range(n), min(k, n)))


def _rules_block(rules: list[dict]) -> str:
    lines = ["# 変換規則表（標準語 → 大阪弁）"]
    for r in rules:
        s = f"- {r['key']}: {r['rule']}"
        if r.get("sample"):
            s += f"（例: {r['sample']}）"
        lines.append(s)
    return "\n".join(lines)


def _examples_block(examples: list[dict]) -> str:
    lines = ["# 対訳の例（標準語 → 大阪市内の話者の発話）"]
    for e in examples:
        lines.append(f"標準語: {e['standard']}\n大阪弁: {e['dialect']}")
    return "\n".join(lines)


def pilot_prompt(kind: str, rules: list[dict], examples: list[dict], *, sources: list[str] | None = None,
                 n: int | None = None) -> str:
    """試作の指示文。kind = "convert"（sources を変換）か "free"（n 文を自由に）。全生成元で同じ文面。"""
    if kind == "convert":
        task = CONVERT_TASK.format(n=len(sources), sources="\n".join(sources))
    elif kind == "free":
        task = FREE_TASK.format(n=n)
    else:
        raise ValueError(kind)
    return "\n\n".join([PILOT_HEADER, _rules_block(rules), _examples_block(examples), task])


_THINK = re.compile(r"<think>.*?</think>", re.S)
_CHANNEL = re.compile(r"<\|channel>.*?<channel\|>", re.S)
_BULLET = re.compile(r"^\s*(?:\(?\d+\s*[\.．\)）:：、]|[-*•・])\s*")
_PREFIX = re.compile(r"^(?:大阪弁|方言)\s*[:：]\s*")


def clean_lines(raw: str) -> list[str]:
    """出力の機械的な整形: 思考タグ・コードフェンス・行頭の番号や記号・「大阪弁:」を除き、空行を捨てる。"""
    t = _CHANNEL.sub("", _THINK.sub("", raw))
    out = []
    for ln in t.splitlines():
        if ln.strip().startswith("```"):
            continue
        ln = _PREFIX.sub("", _BULLET.sub("", ln)).strip()
        if ln:
            out.append(ln)
    return out


# ---- 規則表の機械的な検査（内容の良し悪しは判断しない。壊れた形だけを落とす） ----

BANNED_WORDS = ("まんねん", "でっせ", "どす")  # 指示文の禁止リスト（商人ことば・京都）
KOBE_TOU = re.compile(r"[っし]とう(?:[。、！？ね]|$)")  # 神戸の「〜とう」（知っとう・しとう）
_ARROW = re.compile(r"\s*(?:→|->|⇒)\s*")
_QUOTED_PAIR = re.compile(r"「([^」]*)」\s*(?:→|->|⇒)\s*「([^」]*)」")  # 「X」→「Y」
_QUOTED = re.compile(r"「([^」]*)」")  # 「X→Y」（括弧の中に矢印。Codex の表はこの書き方）


def _self_pairs(rule: str) -> list[tuple[str, str]]:
    """規則の文から X→X（自己置換）の組を両方の書き方で取り出す。1 組でもあれば規則を落とす。"""
    pairs = [(a.strip(), b.strip()) for a, b in _QUOTED_PAIR.findall(rule)]
    for q in _QUOTED.findall(rule):
        parts = [x.strip() for x in _ARROW.split(q)]
        pairs += list(zip(parts, parts[1:]))
    return [(a, b) for a, b in pairs if a and a == b]


def check_rules(rules: list[dict]) -> tuple[list[int], list[dict]]:
    """壊れた規則を機械的な条件だけで落とす。返り値は (残す番号, [{index, reason}])。
    条件: 空欄（key・rule・sample）、自己置換（例「A → A」や規則「X」→「X」）、禁止リストの語。"""
    kept, dropped = [], []
    for n, r in enumerate(rules):
        reason = None
        for f in ("key", "rule", "sample"):
            v = r.get(f) if isinstance(r, dict) else None
            if not isinstance(v, str) or not v.strip():
                reason = f"empty field: {f}"
                break
        if reason is None:
            parts = _ARROW.split(r["sample"].strip())
            if len(parts) == 2 and parts[0].strip() == parts[1].strip():
                reason = "self-replacement in sample"
            elif _self_pairs(r["rule"]):
                reason = "self-replacement in rule: " + "、".join(f"{a}→{b}" for a, b in _self_pairs(r["rule"]))
        if reason is None:
            text = " ".join(r[f] for f in ("key", "rule", "sample"))
            hit = [w for w in BANNED_WORDS if w in text]
            if hit:
                reason = f"banned word: {hit[0]}"
            elif KOBE_TOU.search(text):
                reason = "banned word: 〜とう (Kobe)"
        if reason is None:
            kept.append(n)
        else:
            dropped.append({"index": n, "reason": reason})
    return kept, dropped


# ---- 確認項目 ----

def display_text(text: str) -> str:
    """表示用に文末の句読点だけそろえる（生成元が文末でわからないように）。保存データは変えない。"""
    t = text.strip()
    while t and t[-1] in "。．.":
        t = t[:-1].rstrip()
    if not t:
        return t
    if t[-1] in "?!":
        t = t[:-1] + {"?": "？", "!": "！"}[t[-1]]
    return t if t[-1] in "？！" else t + "。"


def position_order(generators, *, seed: int = SEED) -> list[list[str]]:
    """表示位置の Williams 方格（生成元数が偶数のとき）。行 r の j 番目の位置に来る生成元。
    問 n は行 n % 生成元数 を使うので、生成元数の倍数の問で、各生成元が各位置に同じ回数ずつ来て、
    さらに「すぐ前に来る生成元」の組も同じ回数ずつになる（順番の持ち越しの偏りを消す）。"""
    gens = sorted(generators)
    random.Random(f"{seed}:positions").shuffle(gens)
    n = len(gens)
    first, lo, hi = [0], 1, n - 1  # 0, 1, n-1, 2, n-2, ...
    while len(first) < n:
        first.append(lo)
        lo += 1
        if len(first) < n:
            first.append(hi)
            hi -= 1
    return [[gens[(c + r) % n] for c in first] for r in range(n)]


def merged_slot(gens: list[str], row: list[str], item_id: str, *, seed: int = SEED) -> int:
    """同じ文にまとめた候補の位置: その生成元たちに割り当てた位置のうち 1 つを固定シードで選ぶ。"""
    slots = sorted(row.index(g) for g in gens)
    return random.Random(f"{seed}:{item_id}:merge").choice(slots)


def review_items(rules: list[dict], pilot: dict[str, list[dict]], *, key_out: dict, seed: int = SEED,
                 n_rules: int = 10, max_compare: int = 30) -> list[dict]:
    """確認ページ用の項目（テキスト表示モード）。
    rule: 機械的な検査（check_rules）を通った規則から sample_rule_indices の 10 件。
    model_compare: 同じ課題・番号の 4 生成元の文を、生成元を伏せて並べ、候補ごとに自然／不自然を判定してもらう。
    表示上同じ文（display_text が同じ）は 1 つにまとめる。表示位置はラテン方格（position_order）で生成元ごとに均等にし、
    まとめた候補はその生成元に割り当てた位置のうち 1 つ（merged_slot、固定シード）に置く。
    対応表は key_out[id] = {label: [generator, ...]}。"""
    items = []
    kept, _ = check_rules(rules)
    for n, p in enumerate(sample_rule_indices(len(kept), k=n_rules, seed=seed), 1):
        i = kept[p]
        r = rules[i]
        items.append({
            "id": f"rule-{n:04d}", "kind": "rule", "text": f"【{r['key']}】{r['rule']}",
            "candidates": [{"label": "A", "text": r.get("sample", "")}],
            "meta": {"mode": "text", "rule_index": i},
        })
    groups: dict[tuple, dict] = {}
    for gen, recs in pilot.items():
        for rec in recs:
            m = rec["meta"]
            g = groups.setdefault((0 if m["task"] == "convert" else 1, m["index"]), {"input": m.get("input"), "c": {}})
            g["c"][gen] = display_text(rec["text"])
    if len(groups) > max_compare:
        raise ValueError(f"model_compare items {len(groups)} > budget {max_compare}")
    order = position_order(pilot.keys(), seed=seed)
    ask = "大阪市内の今の話し言葉として、それぞれの文が自然か不自然かを判定してください（同じ文は 1 つにまとめています）。"
    for n, ((task, idx), g) in enumerate(sorted(groups.items())):
        iid = f"model_compare-{n + 1:04d}"
        row = order[n % len(order)]
        merged: dict[str, list[str]] = {}
        for gen in row:
            if gen in g["c"]:
                merged.setdefault(g["c"][gen], []).append(gen)
        slot = {t: merged_slot(gens, row, iid, seed=seed) if len(gens) > 1 else row.index(gens[0])
                for t, gens in merged.items()}
        merged = dict(sorted(merged.items(), key=lambda kv: slot[kv[0]]))
        if task == 0:
            text = f"標準語: {g['input']}\nこの文を大阪弁にしたものです。{ask}"
        else:
            text = f"自由に書かせた文（{idx + 1} 番目）です。{ask}"
        out, key = [], {}
        for j, (t, gens) in enumerate(merged.items()):  # 割り当てた位置の順
            label = chr(ord("A") + j)
            out.append({"label": label, "text": t})
            key[label] = gens
        key_out[iid] = key
        items.append({"id": iid, "kind": "model_compare", "text": text, "candidates": out,
                      "meta": {"mode": "text", "judge": "each", "task": "convert" if task == 0 else "free", "index": idx}})
    return items


def aggregate(results: list[dict], key: dict) -> dict[str, dict]:
    """生成元ごとの自然率。まとめた候補は、それを出した全生成元に 1 件ずつ数える。未判定の候補は数えない。"""
    out = {g: {"natural": 0, "judged": 0, "rate": None} for k in key.values() for gens in k.values() for g in gens}
    for r in results:
        k = key.get(r.get("id"))
        if not k or not isinstance(r.get("cands"), dict):
            continue
        for label, v in r["cands"].items():
            if v not in ("natural", "unnatural"):
                continue
            for g in k.get(label, []):
                out[g]["judged"] += 1
                out[g]["natural"] += v == "natural"
    for a in out.values():
        a["rate"] = a["natural"] / a["judged"] if a["judged"] else None
    return out


def write_key(path: Path, key: dict, review_dir: Path) -> None:
    """生成元の対応表を保存する。ブラウザが読むディレクトリ（review_dir）の中には書かない。"""
    path, rd = Path(path).resolve(), Path(review_dir).resolve()
    if path == rd or rd in path.parents:
        raise ValueError("対応表をブラウザが読むディレクトリに置いてはいけません")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(key, ensure_ascii=False, indent=1), encoding="utf-8")
