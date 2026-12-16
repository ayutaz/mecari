# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""京阪アクセントの評価（語単位・句単位）と基準線 B0 / B1。

語単位のラベルは上野式（H0, H2, L0, L2 ...）。register = 先頭の H/L、nucleus = 数字、full = 両方一致。

句単位は mcorpus 形式（`表層(読み)表層(読み)...`）を読む。
  - `^` は句の始まり（高始まり）、`^L` は低始まり、`!` は直前の拍が核（句内の拍数で数える）、`_N` は核 N。
  - 括弧の中は空白で単位に分かれ、`^` / `^L` の付いた単位で新しい句が始まる。付かない単位は直前の句の続き。
  - 句の境界は文頭からの拍数（括弧内の読みだけを数え、{sil-m} などは無視）で表す。
  - boundary_f1: 句頭の位置の集合の F1（全文を通した micro）。
  - register_acc / nucleus_acc / full_acc: 正解の句のうち、同じ位置から始まる予測の句があり、
    高低（register）／核位置（nucleus）／両方 が一致した割合（境界を外した句は不正解）。
    `^L` の違いは register だけ、核位置の違いは nucleus だけを下げる。
  - sentence_exact: 全ての句頭・高低・核が一致した文の割合。
予測と正解の拍数が違う文は、拍の位置がずれて境界が合わない（その分だけ下がる）。
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path
import os
from dataclasses import dataclass

from .rules import DEFAULT_LABEL, Rules, mora_bucket, read_rules_tsv, tokyo_type
from .wiktionary import Pair, morae, read_pairs_tsv

# 公開モデル（mecari_prons_pitch.bin）のパスは --model か環境変数で与える（個人のパスを既定値にしない）。
MODEL_ENV = "KEIHAN_PUBLIC_MODEL"
DEFAULT_BIN_DIR = "/root/keihan-work/ref-bin"
DEFAULT_DATA_DIR = str(Path(__file__).resolve().parents[5] / "data" / "keihan")


# ---------------------------------------------------------------- 語単位
@dataclass(frozen=True)
class WordScores:
    full: float
    register: float
    nucleus: float
    n: int


def _split_label(lab: str) -> tuple[str, str]:
    return lab[:1], lab[1:]


def word_accuracy(pred: dict[str, str], gold: dict[str, str]) -> WordScores:
    """gold のキーを分母にする。pred に無いキーは不正解。"""
    n = len(gold)
    full = reg = nuc = 0
    for k, g in gold.items():
        p = pred.get(k)
        if p is None:
            continue
        pr, pn = _split_label(p)
        gr, gn = _split_label(g)
        reg += pr == gr
        nuc += pn == gn
        full += p == g
    d = n or 1
    return WordScores(full / d, reg / d, nuc / d, n)


# ---------------------------------------------------------------- 句単位
@dataclass(frozen=True)
class Phrase:
    start: int
    low: bool
    nucleus: int  # 0 = 核なし


# mcorpus の表層は ( ) { } \ を \ でエスケープする（例: 全角括弧は \( \) に正規化されて出る）。
# エスケープを先に 1 つの単位として読み飛ばし、エスケープしていない ( ) だけを読みの括弧とみなす。
_PRON = re.compile(r"\\.|\(([^()]*)\)")
_UNDERSCORE = re.compile(r"_(\d+)")


def parse_mcorpus_line(line: str) -> tuple[list[Phrase], int]:
    """1 文の句のリストと総拍数を返す。"""
    phrases: list[list] = []  # [start, low, nucleus]
    pos = 0
    in_phrase_morae = 0
    for m in _PRON.finditer(line):
        if m.group(1) is None:  # エスケープした文字（表層の一部）
            continue
        for unit in m.group(1).split():
            low = False
            new = False
            if unit.startswith("^L"):
                unit, low, new = unit[2:], True, True
            elif unit.startswith("^"):
                unit, new = unit[1:], True
            if new or not phrases:
                phrases.append([pos, low, 0])
                in_phrase_morae = 0
            nuc = 0
            um = _UNDERSCORE.search(unit)
            if um:
                nuc = int(um.group(1))
                unit = _UNDERSCORE.sub("", unit)
            if "!" in unit:
                head, _, _ = unit.partition("!")
                nuc = in_phrase_morae + morae(head)
                unit = unit.replace("!", "")
            if nuc and not phrases[-1][2]:
                phrases[-1][2] = nuc
            k = morae(unit)
            in_phrase_morae += k
            pos += k
    return [Phrase(*p) for p in phrases], pos


@dataclass(frozen=True)
class PhraseScores:
    boundary_f1: float
    register_acc: float
    nucleus_acc: float
    full_acc: float
    sentence_exact: float
    n_sentences: int = 0
    n_gold_phrases: int = 0


def phrase_accuracy(pred_mcorpus: list[str], gold_mcorpus: list[str],
                    ambiguous: dict[int, set[int]] | None = None) -> PhraseScores:
    """ambiguous: {文の番号: {句の番号}}。ここに挙げた正解の句は、予測の核が 0 でも句末（句の拍数）でも正解にする
    （平板と句末核は高低が同じで見分けられないため）。nucleus_acc / full_acc / sentence_exact に効く。
    省略時は従来と同じ厳密な採点。"""
    if len(pred_mcorpus) != len(gold_mcorpus):
        raise ValueError(f"行数が違う: pred {len(pred_mcorpus)} / gold {len(gold_mcorpus)}")
    tp = n_pred = n_gold = reg = nuc = full = exact = 0
    for si, (pl, gl) in enumerate(zip(pred_mcorpus, gold_mcorpus)):
        pp, _ = parse_mcorpus_line(pl)
        gp, gtotal = parse_mcorpus_line(gl)
        amb = (ambiguous or {}).get(si, set())
        pmap = {p.start: p for p in pp}
        n_pred += len(pp)
        n_gold += len(gp)
        all_ok = len(pp) == len(gp)
        for gi, g in enumerate(gp):
            p = pmap.get(g.start)
            if p is None:
                all_ok = False
                continue
            tp += 1
            r = p.low == g.low
            nu = p.nucleus == g.nucleus
            if gi in amb:
                m = (gp[gi + 1].start if gi + 1 < len(gp) else gtotal) - g.start
                nu = p.nucleus in (0, m)
            reg += r
            nuc += nu
            full += r and nu
            all_ok = all_ok and r and nu
        exact += all_ok
    prec = tp / n_pred if n_pred else 0.0
    rec = tp / n_gold if n_gold else 0.0
    f1 = 2 * prec * rec / (prec + rec) if prec + rec else 0.0
    dg = n_gold or 1
    return PhraseScores(f1, reg / dg, nuc / dg, full / dg, exact / (len(gold_mcorpus) or 1),
                        len(gold_mcorpus), n_gold)


@dataclass(frozen=True)
class MoraPitchScores:
    mora_pitch_acc: float
    n_moras: int
    n_sentences: int
    n_length_mismatch: int  # 拍数が金データと違い、全拍を不一致とみなした文の数


def _phrase_pitch(m: int, low: bool, k: int) -> str:
    # 出典: review クローンの keihan_tools.eval_sentences.phrase_pitch / mcorpus_to_pitch と同じ表示規則。
    #   高起・核なし: 全部 H / 高起・核 k: 1..k が H、以降 L / 低起・核 k: 1..k-1 が L、k が H、以降 L /
    #   低起・核なし: 最後の拍だけ H（1 拍の句は L）。
    k = min(k, m)
    if not low:
        return "H" * m if k == 0 else "H" * k + "L" * (m - k)
    if k == 0:
        return "L" if m == 1 else "L" * (m - 1) + "H"
    return "L" * (k - 1) + "H" + "L" * (m - k)


def mcorpus_to_pitch(line: str) -> str:
    """mcorpus 1 文を拍ごとの H/L 文字列にする（eval_sentences.mcorpus_to_pitch の高低部分と同じ規則）。"""
    ph, total = parse_mcorpus_line(line)
    out = []
    for i, p in enumerate(ph):
        end = ph[i + 1].start if i + 1 < len(ph) else total
        out.append(_phrase_pitch(end - p.start, p.low, p.nucleus))
    return "".join(out)


def _read_jsonl(path: str) -> list[dict]:
    import json

    with open(path, encoding="utf-8") as f:
        return [json.loads(ln) for ln in f if ln.strip()]


def _check_gold_pitch(rows: list[dict], gold_mcorpus: list[str]) -> None:
    """gold_pitch.jsonl が gold.mcorpus と同じ行順であることを、拍数の一致で確かめる。"""
    if len(rows) != len(gold_mcorpus):
        raise ValueError(f"行数が違う: gold_pitch {len(rows)} / gold mcorpus {len(gold_mcorpus)}")
    for i, (r, line) in enumerate(zip(rows, gold_mcorpus), 1):
        ph, total = parse_mcorpus_line(line)
        if len(r["moras"]) != total or len(r["pitch"]) != total:
            raise ValueError(
                f"gold_pitch の行 {i}（id={r.get('id')}）が gold mcorpus と合わない: "
                f"moras {len(r['moras'])} / pitch {len(r['pitch'])} / mcorpus {total} 拍。行順を確認")
        bad = [k for k in r.get("ambiguous_final", []) if not 0 <= k < len(ph)]
        if bad:
            raise ValueError(f"gold_pitch の行 {i}（id={r.get('id')}）の ambiguous_final {bad} が句数 {len(ph)} の範囲外")


def ambiguous_from_gold_pitch(path: str, gold_mcorpus: list[str]) -> dict[int, set[int]]:
    """gold_pitch.jsonl の ambiguous_final を {文の番号: {句の番号}} にする（空の文は含めない）。
    gold_mcorpus と行ごとに拍数を突き合わせ、順序違い・範囲外の句番号は ValueError。"""
    rows = _read_jsonl(path)
    _check_gold_pitch(rows, gold_mcorpus)
    return {i: set(r["ambiguous_final"]) for i, r in enumerate(rows) if r.get("ambiguous_final")}


def mora_pitch_acc(pred_mcorpus: list[str], gold_pitch_jsonl: str, gold_mcorpus: list[str]) -> MoraPitchScores:
    """拍ごとの H/L 一致率（句の境界に依存しない）。拍数が違う文は全拍を不一致として数え、文数を記録する。"""
    gold = _read_jsonl(gold_pitch_jsonl)
    _check_gold_pitch(gold, gold_mcorpus)
    if len(gold) != len(pred_mcorpus):
        raise ValueError(f"行数が違う: pred {len(pred_mcorpus)} / gold {len(gold)}")
    ok = n = bad = 0
    for line, g in zip(pred_mcorpus, gold):
        gp = g["pitch"]
        pp = mcorpus_to_pitch(line)
        n += len(gp)
        if len(pp) != len(gp):
            bad += 1
            continue
        ok += sum(a == b for a, b in zip(pp, gp))
    return MoraPitchScores(ok / n if n else 0.0, n, len(gold), bad)


# ---------------------------------------------------------------- 基準線
def word_key(p: Pair) -> str:
    return f"{p.page}\t{p.reading}\t{p.tokyo_acc}\t{p.label}"  # 同じ語・核でラベルが違う対があるので区別に使う（予測には使わない）


def tokyo_from_mcorpus_line(line: str) -> tuple[int, int, int]:
    """単語 1 つを解析した mcorpus 行から (総拍数, 東京の核, 句数)。核 0 = 平板。

    核は「核を持つ最初の句」の語頭からの絶対位置（句の開始拍 + 句内の核）。句が複数に割れた語でも
    核のある句の核を使う。制限: 核のある句が 2 つ以上あるときは最初の核だけを見る。句が複数に割れた語は
    本来 1 語として持つ核と一致するとは限らない（1 語 = 1 つの核という近似）。
    """
    ph, total = parse_mcorpus_line(line)
    if not ph:
        return total, 0, 0
    for p in ph:
        if p.nucleus:
            return total, p.start + p.nucleus, len(ph)
    return total, 0, len(ph)


def _split_output(text: str, n: int) -> list[str]:
    lines = text.split("\n")
    if lines and lines[-1] == "":
        lines.pop()  # 末尾の改行
    if len(lines) != n:
        raise RuntimeError(f"出力行数 {len(lines)} が入力 {n} と合わない")
    return lines


def default_model() -> str:
    """環境変数 KEIHAN_PUBLIC_MODEL の公開モデルのパス。未設定か、ファイルが無ければ RuntimeError。"""
    m = os.environ.get(MODEL_ENV, "")
    if not m:
        raise RuntimeError(
            f"公開モデル（mecari_prons_pitch.bin）のパスを環境変数 {MODEL_ENV} で与えてください"
            "（keihan-eval では --model でも可。既定値なし）")
    if not os.path.isfile(m):
        raise RuntimeError(f"環境変数 {MODEL_ENV} の公開モデルが見つかりません: {m}")
    return m


def run_public_model(surfaces: list[str], model: str | None = None, bin_dir: str = DEFAULT_BIN_DIR) -> list[str]:
    """公開モデル（参照バイナリ）で 1 行 1 語を解析し、mcorpus の各行を返す。model が None なら default_model()。"""
    model = model or default_model()
    with tempfile.TemporaryDirectory() as td:
        inp, out = os.path.join(td, "in.txt"), os.path.join(td, "out.mcorpus")
        with open(inp, "w", encoding="utf-8") as f:
            f.write("\n".join(s.replace("\n", " ") for s in surfaces) + "\n")
        env = dict(os.environ, RUNFILES_DIR=os.path.join(bin_dir, "mecari_analyze_main.runfiles"))
        subprocess.run(
            [os.path.join(bin_dir, "mecari_analyze_main"), f"--model={model}", f"--input={inp}",
             "--input_format=plain", "--output_format=mcorpus", f"--output={out}"],
            check=True, env=env, stderr=subprocess.DEVNULL)
        with open(out, encoding="utf-8") as f:
            text = f.read()
    return _split_output(text, len(surfaces))


def predict_tokyo(pairs: list[Pair], model: str | None = None,
                  bin_dir: str = DEFAULT_BIN_DIR) -> tuple[dict[str, tuple[int, int]], dict[str, int]]:
    """各語の (予測した読みの拍数, 予測した東京の核)。正解の情報は使わない。
    予測の読みが違う／句が複数の語の数も返す。"""
    lines = run_public_model([p.page for p in pairs], model, bin_dir)
    pred: dict[str, tuple[int, int]] = {}
    stat = {"reading_mismatch": 0, "multi_phrase": 0, "no_output": 0}
    for p, ln in zip(pairs, lines):
        total, acc, nph = tokyo_from_mcorpus_line(ln)
        if nph == 0:
            stat["no_output"] += 1
        stat["multi_phrase"] += nph > 1
        stat["reading_mismatch"] += total != p.morae
        pred[word_key(p)] = (total, acc)  # 拍数も予測の読みから（正解の読みは使わない）
    return pred, stat


def _convert(rules: Rules, m: int, acc: int) -> str:
    t = tokyo_type(m, acc)
    if t is None:  # 予測の核が拍数を超える等。規則では決まらないので既定値
        return DEFAULT_LABEL
    return rules.get((mora_bucket(m), t), DEFAULT_LABEL)


def baseline_b0(pairs: list[Pair], rules: Rules, pred_tokyo: dict[str, tuple[int, int]]) -> dict[str, str]:
    """B0 = 公開モデルの東京の核の予測 + 規則表の変換。"""
    return {word_key(p): _convert(rules, *pred_tokyo[word_key(p)]) for p in pairs}


Lexicon = dict[tuple[str, str], str]


def build_lexicon(train_pairs: list[Pair]) -> Lexicon:
    """TRAIN 側の (表層, 読み) -> ラベル（多数決。同数は辞書順）。heldout の語は渡さないこと。"""
    import collections

    votes: dict[tuple[str, str], collections.Counter] = collections.defaultdict(collections.Counter)
    for t in train_pairs:
        if t.label != "L1":
            votes[(t.page, t.reading)][t.label] += 1
    return {k: min(c, key=lambda lab: (-c[lab], lab)) for k, c in votes.items()}


def baseline_b1(pairs: list[Pair], rules: Rules, pred_tokyo: dict[str, tuple[int, int]],
                train_pairs: list[Pair]) -> dict[str, str]:
    """B1 = B0 + Wiktionary 辞書引き（TRAIN 側のみ）。評価対象が heldout なら辞書に当たらず B0 と一致する。"""
    lex = build_lexicon(train_pairs)
    out = baseline_b0(pairs, rules, pred_tokyo)
    for p in pairs:
        lab = lex.get((p.page, p.reading))
        if lab:
            out[word_key(p)] = lab
    return out


# group(1) = 読みの括弧の前の文字列（表層。\ でエスケープした ( ) { } \ を含みうる）、group(2) = 読み
_TOKEN = re.compile(r"((?:\\.|[^()\\])*)\(([^()]*)\)")


def iter_tokens(line: str):
    """行頭から隙間なく _TOKEN を当てていく。finditer と違い、照合に失敗した位置から 1 文字ずらして
    探し直さないので、エスケープした括弧（\\( など）の途中を読みの括弧と取り違えない。残りは呼び出し側の tail。"""
    pos = 0
    while True:
        m = _TOKEN.match(line, pos)
        if not m:
            return
        yield m
        pos = m.end()


def split_prefix(prefix: str) -> tuple[str, str]:
    """トークンの括弧の前の部分（`、{sil-m}会社` など）を（前に付く記号, 表層）に分け、注記（`{...}`）と
    エスケープ（`\\}` など）を外す。前の部分は、エスケープされていない最後の `}` までとみなす。"""
    cut = 0
    i = 0
    while i < len(prefix):
        c = prefix[i]
        if c == "\\":
            i += 2
            continue
        if c == "}":
            cut = i + 1
        i += 1
    unesc = lambda s: re.sub(r"\\(.)", r"\1", s)  # noqa: E731
    lead = re.sub(r"\{(?:\\.|[^{}\\])*\}", "", prefix[:cut])
    return unesc(lead), unesc(prefix[cut:])


def token_surface(prefix: str) -> str:
    """トークンの括弧の前の部分から表層だけを取る（split_prefix の表層）。"""
    return split_prefix(prefix)[1]


def _label_to_marks(label: str, m: int) -> tuple[bool, int]:
    nuc = int(label[1:] or 0)
    return label[:1] == "L", min(nuc, m)


def _insert_nucleus(text: str, k: int) -> str:
    """text の先頭から k 拍目の直後（直後の小書きかなの後ろ）に ! を入れる。"""
    n = 0
    for i, c in enumerate(text):
        if c not in "ゃゅょぁぃぅぇぉゎャュョァィゥェォヮ" and not c.isspace():
            n += 1
            if n == k:
                j = i + 1
                while j < len(text) and text[j] in "ゃゅょぁぃぅぇぉゎャュョァィゥェォヮ":
                    j += 1
                return text[:j] + "!" + text[j:]
    return text


def convert_mcorpus_to_keihan(line: str, rules: Rules, lexicon: Lexicon | None = None) -> str:
    """公開モデル（東京）の mcorpus 1 文を京阪の記法に書き換える。

    句ごとに（拍数, 東京の核）で規則表を引き、^ / ^L と ! を付け直す。lexicon（TRAIN 側のみ）があるとき、
    1 語だけで 1 句をなす語は (表層, 読み) の辞書値を使う（B1）。句内の単位の区切り（空白）と単語の括弧は保つ。
    """
    toks = []  # [prefix, [unit dict]]
    pos_end = 0
    for mt in iter_tokens(line):
        units = []
        for u in mt.group(2).split():
            new = low = False
            if u.startswith("^L"):
                u, new, low = u[2:], True, True
            elif u.startswith("^"):
                u, new = u[1:], True
            nuc = None
            um = _UNDERSCORE.search(u)
            if um:
                nuc = int(um.group(1))
                u = _UNDERSCORE.sub("", u)
            bang = "!" in u
            head = u.partition("!")[0]
            u = u.replace("!", "")
            units.append({"text": u, "new": new, "bang": bang, "head": head, "nuc": nuc})
        toks.append((mt.group(1), units))
        pos_end = mt.end()
    tail = line[pos_end:]
    # 句にまとめる
    phrases: list[list[tuple[int, int]]] = []
    for ti, (_, units) in enumerate(toks):
        for ui, u in enumerate(units):
            if u["new"] or not phrases:
                phrases.append([])
            phrases[-1].append((ti, ui))
    for ph in phrases:
        m = 0
        nuc = 0
        for ti, ui in ph:
            u = toks[ti][1][ui]
            if u["nuc"] and not nuc:
                nuc = u["nuc"]
            elif u["bang"] and not nuc:
                nuc = m + morae(u["head"])
            m += morae(u["text"])
        label = None
        if lexicon is not None and len({ti for ti, _ in ph}) == 1:
            ti = ph[0][0]
            prefix, units = toks[ti]
            if len(ph) == len(units):  # その語の全単位が 1 句
                surface = token_surface(prefix)
                reading = "".join(x["text"] for x in units)
                label = lexicon.get((surface, reading))
        if label is None:
            t = tokyo_type(m, nuc) if m else None
            label = DEFAULT_LABEL if t is None else rules.get((mora_bucket(m), t), DEFAULT_LABEL)
        low, k = _label_to_marks(label, m)
        done = 0
        for idx, (ti, ui) in enumerate(ph):
            u = toks[ti][1][ui]
            text = u["text"]
            km = morae(text)
            out = text
            if k and done < k <= done + km:
                out = _insert_nucleus(text, k - done)
            done += km
            u["out"] = ("^L" if low else "^") + out if idx == 0 else out
    parts = []
    for prefix, units in toks:
        parts.append(f"{prefix}({' '.join(u['out'] for u in units)})")
    return "".join(parts) + tail


def baseline_b0_mcorpus(lines: list[str], rules: Rules) -> list[str]:
    """B0 の句単位出力。公開モデルの mcorpus 行を規則表で京阪記法にしたもの。"""
    return [convert_mcorpus_to_keihan(ln, rules) for ln in lines]


def baseline_b1_mcorpus(lines: list[str], rules: Rules, train_pairs: list[Pair]) -> list[str]:
    """B1 の句単位出力（B0 + TRAIN 側の辞書引き）。"""
    lex = build_lexicon(train_pairs)
    return [convert_mcorpus_to_keihan(ln, rules, lex) for ln in lines]


def gold_rule_baseline(pairs: list[Pair], rules: Rules) -> dict[str, str]:
    """B2 の「正解の東京の核を与えたときの規則」。"""
    return {word_key(p): _convert(rules, p.morae, p.tokyo_acc) for p in pairs}


# ---------------------------------------------------------------- CLI
def _fmt(name: str, s: WordScores) -> str:
    return f"{name}: full {s.full:.3f} / register {s.register:.3f} / nucleus {s.nucleus:.3f} (n={s.n})"


def _word_cmd(a: argparse.Namespace) -> None:
    d = a.data_dir
    pairs = read_pairs_tsv(f"{d}/wiktionary/pairs.tsv")
    split = read_split(f"{d}/wiktionary/split.tsv")
    heldout = [p for p in pairs if split[p.reading] == "heldout"]
    train = [p for p in pairs if split[p.reading] == "train"]
    rules = read_rules_tsv(f"{d}/rules/tokyo_to_keihan.tsv")
    gold = {word_key(p): p.label for p in heldout}
    pred_tokyo, stat = predict_tokyo(heldout, a.model, a.bin_dir)
    b0 = baseline_b0(heldout, rules, pred_tokyo)
    b1 = baseline_b1(heldout, rules, pred_tokyo, train)
    rows = [("B2 (gold Tokyo + rule)", gold_rule_baseline(heldout, rules)), ("B0", b0), ("B1", b1)]
    for name, pr in rows:
        print(_fmt(name, word_accuracy(pr, gold)))
    hit = sum(1 for p in heldout if pred_tokyo[word_key(p)][1] == p.tokyo_acc)
    print(f"public model Tokyo acc == Wiktionary acc: {hit}/{len(heldout)} ({hit / len(heldout):.3f})")
    print("model output stats:", stat)
    if a.out:
        with open(a.out, "w", encoding="utf-8") as f:
            f.write("page\treading\ttokyo_gold\ttokyo_pred\tgold\tb0\tb1\n")
            for p in heldout:
                k = word_key(p)
                f.write(f"{p.page}\t{p.reading}\t{p.tokyo_acc}\t{pred_tokyo[k][1]}\t{p.label}\t{b0[k]}\t{b1[k]}\n")


def read_split(path: str) -> dict[str, str]:
    with open(path, encoding="utf-8") as f:
        return dict(ln.rstrip("\n").split("\t")[:2] for ln in list(f)[1:])


def _phrase_baseline_cmd(a: argparse.Namespace) -> None:
    d = a.data_dir
    rules = read_rules_tsv(f"{d}/rules/tokyo_to_keihan.tsv")
    with open(a.input, encoding="utf-8") as f:
        sents = [ln for ln in f.read().split("\n") if ln.strip()]
    lines = run_public_model(sents, a.model, a.bin_dir)
    if a.b1:
        pairs = read_pairs_tsv(f"{d}/wiktionary/pairs.tsv")
        split = read_split(f"{d}/wiktionary/split.tsv")
        out = baseline_b1_mcorpus(lines, rules, [p for p in pairs if split[p.reading] == "train"])
    else:
        out = baseline_b0_mcorpus(lines, rules)
    with open(a.out, "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    print(f"wrote {len(out)} sentences ({'B1' if a.b1 else 'B0'}) -> {a.out}")


def _phrase_cmd(a: argparse.Namespace) -> None:
    rd = lambda path: open(path, encoding="utf-8").read().rstrip("\n").split("\n")
    pred = rd(a.pred)
    gold = rd(a.gold)
    amb = ambiguous_from_gold_pitch(a.gold_pitch, gold) if a.gold_pitch else None
    s = phrase_accuracy(pred, gold, amb)
    print(f"boundary_f1 {s.boundary_f1:.3f} / register {s.register_acc:.3f} / nucleus {s.nucleus_acc:.3f} / "
          f"full {s.full_acc:.3f} / sentence_exact {s.sentence_exact:.3f} "
          f"(sentences={s.n_sentences}, gold phrases={s.n_gold_phrases})")
    if a.gold_pitch:
        m = mora_pitch_acc(pred, a.gold_pitch, gold)
        print(f"mora_pitch_acc {m.mora_pitch_acc:.3f} (moras={m.n_moras}, 拍数不一致の文={m.n_length_mismatch}/{m.n_sentences}); "
              f"曖昧な句（平板/句末核）は {sum(len(v) for v in (amb or {}).values())} 句")


def main(argv: list[str] | None = None) -> None:
    ap = argparse.ArgumentParser(prog="keihan-eval")
    sub = ap.add_subparsers(dest="cmd", required=True)
    w = sub.add_parser("word", help="Wiktionary heldout の語単位評価（B2 / B0 / B1）")
    w.add_argument("data_dir", help="data/keihan")
    w.add_argument("--model", help=f"公開モデルのパス（省略時は環境変数 {MODEL_ENV}）")
    w.add_argument("--bin-dir", default=DEFAULT_BIN_DIR)
    w.add_argument("--out", help="語ごとの予測を書く TSV")
    w.set_defaults(fn=_word_cmd)
    p = sub.add_parser("phrase", help="mcorpus 同士の句単位評価（pred と gold は 1 行 1 文）")
    p.add_argument("--pred", required=True)
    p.add_argument("--gold", required=True)
    p.add_argument("--gold-pitch", help="gold_pitch.jsonl。指定すると曖昧な句（平板/句末核）を許容し、拍ごとの H/L 一致率も出す")
    p.set_defaults(fn=_phrase_cmd)
    pb = sub.add_parser("phrase-baseline", help="公開モデルの出力を京阪記法に変換した B0（--b1 で B1）の mcorpus を書く")
    pb.add_argument("--input", required=True, help="1 行 1 文のプレーンテキスト")
    pb.add_argument("--out", required=True)
    pb.add_argument("--model", help=f"公開モデルのパス（省略時は環境変数 {MODEL_ENV}）")
    pb.add_argument("--bin-dir", default=DEFAULT_BIN_DIR)
    pb.add_argument("--data-dir", default=DEFAULT_DATA_DIR)
    pb.add_argument("--b1", action="store_true", help="TRAIN 側 Wiktionary の辞書引きを足す")
    pb.set_defaults(fn=_phrase_baseline_cmd)
    a = ap.parse_args(argv)
    if hasattr(a, "model") and not a.model:
        try:
            a.model = default_model()
        except RuntimeError as e:
            ap.error(str(e))
    a.fn(a)


if __name__ == "__main__":
    main(sys.argv[1:])
