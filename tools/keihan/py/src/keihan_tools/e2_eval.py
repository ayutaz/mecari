# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""E2 の評価: 京阪モデル（2 段構成）の語単位の正解率と、評価文での構造の検査。

- 語単位: Wiktionary の heldout 語（B4 と同じ 850 語）を 1 行 1 語で 2 段構成
  （`mecari_analyze_main --model=<公開モデル> --keihan_accent_model=<京阪モデル>`）に通し、
  出力 mcorpus の最初の句の式（^ / ^L）と、核を持つ最初の句の語頭からの核の位置を上野式ラベル（H2, L0 ...）にする。
  B4 の B0 と同じ数え方（`tokyo_from_mcorpus_line` と同じ「最初の核」）。
- 構造の検査（評価文 100 文、正解との比較はしない）:
  - L1（低起で句の 1 拍目に核）が無いこと
  - 句の中で式（low_onset）がそろっていること（LTSV の部分ごとの low_onset が句頭と同じ）
  - LTSV の pitch 列と、mcorpus から表示規則で作った高低列が一致すること
  - 2 段目が 1 段目と食い違って規則変換に落ちた文（予備）の数（`LOG(WARNING)` の行から数える）
"""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile

from .evaluate import (DEFAULT_BIN_DIR, DEFAULT_DATA_DIR, _split_output, mcorpus_to_pitch, parse_mcorpus_line,
                       read_split, word_accuracy, word_key)
from .wiktionary import Pair, read_pairs_tsv

# A7〜E2b の文言（rule-converted）と、予備が変換器になった E2c 以降の文言（converter）
_FALLBACK = re.compile(r"Two-stage: sentence (\d+) fell back to (?:rule-converted|converter) accents: (.*)$")
KEIHAN_MODES = ("converter", "two_stage", "rules")


def keihan_label_from_mcorpus_line(line: str) -> str | None:
    ph, _ = parse_mcorpus_line(line)
    if not ph:
        return None
    reg = "L" if ph[0].low else "H"
    for p in ph:
        if p.nucleus:
            return f"{reg}{p.start + p.nucleus}"
    return f"{reg}0"


def parse_fallbacks(stderr_text: str) -> dict[int, str]:
    """文番号（1 始まり）-> 予備に落ちた理由。"""
    out = {}
    for ln in stderr_text.splitlines():
        m = _FALLBACK.search(ln)
        if m:
            out[int(m.group(1))] = m.group(2)
    return out


def ltsv_sentences(text: str) -> list[list[dict]]:
    sents: list[list[dict]] = []
    cur: list[dict] = []
    for ln in text.split("\n"):
        if not ln.strip():
            if cur:
                sents.append(cur)
                cur = []
            continue
        cur.append(dict(c.split(":", 1) for c in ln.split("\t") if ":" in c))
    if cur:
        sents.append(cur)
    return sents


def _ltsv_phrases(tokens: list[dict]) -> tuple[list[list[str]], str]:
    """句ごとの部分の low_onset の値と、文全体の pitch（アクセントの無い部分を除く）。"""
    phrases: list[list[str]] = []
    pitch = []
    for t in tokens:
        parts = t.get("pron", "").split(" ")
        lows = t["low_onset"].split(" ") if "low_onset" in t else ["-"] * len(parts)
        pits = t["pitch"].split(" ") if "pitch" in t else ["-"] * len(parts)
        for part, low, pit in zip(parts, lows, pits):
            if low == "-":
                continue
            if part.startswith("^") or not phrases:
                phrases.append([])
            phrases[-1].append(low)
            if pit != "-":
                pitch.append(pit)
    return phrases, "".join(pitch)


def structural_checks(mcorpus_lines: list[str], ltsv_text: str, fallbacks: dict[int, str]) -> dict:
    sents = ltsv_sentences(ltsv_text)
    if len(sents) != len(mcorpus_lines):
        raise ValueError(f"LTSV の文数 {len(sents)} と mcorpus の行数 {len(mcorpus_lines)} が違う")
    r = {"n_sentences": len(mcorpus_lines), "n_phrases": 0, "n_low_phrases": 0, "n_l1": 0,
         "n_register_inconsistent": 0, "n_pitch_mismatch": 0, "n_fallback": len(fallbacks),
         "sentences_with_l1": [], "sentences_register_inconsistent": [], "sentences_pitch_mismatch": []}
    for i, (line, toks) in enumerate(zip(mcorpus_lines, sents), 1):
        ph, _ = parse_mcorpus_line(line)
        r["n_phrases"] += len(ph)
        r["n_low_phrases"] += sum(p.low for p in ph)
        l1 = sum(p.low and p.nucleus == 1 for p in ph)
        r["n_l1"] += l1
        if l1:
            r["sentences_with_l1"].append(i)
        lphr, lpitch = _ltsv_phrases(toks)
        bad = sum(len(set(p)) > 1 for p in lphr)
        r["n_register_inconsistent"] += bad
        if bad:
            r["sentences_register_inconsistent"].append(i)
        if lpitch != mcorpus_to_pitch(line):
            r["n_pitch_mismatch"] += 1
            r["sentences_pitch_mismatch"].append(i)
    return r


# ---------------------------------------------------------------- 基準線と教師（E2b）
_MARKS = re.compile(r"\^L|\^|!|_\d+")


def mcorpus_reading(line: str) -> str:
    """mcorpus 1 行の読み（全トークンの単位をつなぎ、^ / ^L / ! / _N を除く）。"""
    from .evaluate import iter_tokens

    return "".join(_MARKS.sub("", u) for mt in iter_tokens(line) for u in mt.group(2).split())


def converter_word_labels(pairs: list[Pair], stage1_lines: list[str], conv, info=None) -> dict[str, str]:
    """B0′: 公開モデルの予測（読み・拍数・東京の核）を変換器に通す。B0 の規則表を変換器にしただけで、正解は使わない。"""
    from .converter import mecab_info
    from .evaluate import tokyo_from_mcorpus_line

    info = info or mecab_info
    out = {}
    for p, ln in zip(pairs, stage1_lines):
        total, acc, _ = tokyo_from_mcorpus_line(ln)  # 出力が無い語も B0 と同じく（拍数 0・核 0 で）引く
        inf = info(p.page)
        out[word_key(p)] = conv.predict(p.page, mcorpus_reading(ln), total, acc, inf.upos or "?", inf)
    return out


def teacher_word_labels(pairs: list[Pair], stage1_lines: list[str], lexicon, rules, goshu=None,
                        converter=None, info=None) -> dict[str, str]:
    """教師: 銀ラベルの付け器（silver.label_sentence）を 1 語ずつの 1 段目の出力に当てたときのラベル。"""
    from .silver import label_sentence

    out = {}
    for p, ln in zip(pairs, stage1_lines):
        lab = keihan_label_from_mcorpus_line(label_sentence(ln, lexicon, rules, goshu, converter, info))
        if lab is not None:
            out[word_key(p)] = lab
    return out


def gold_word_lines(pairs: list[Pair], stage1_lines: list[str], rules) -> tuple[list[str], dict[str, int]]:
    """E2 の比較実験: 正解のラベルを 1 語 1 行の mcorpus にする（1 トークンで、拍数が合う語だけ）。"""
    from .e2_data import has_l1
    from .evaluate import iter_tokens, token_surface
    from .silver import label_sentence
    from .wiktionary import kata2hira, morae

    lines: list[str] = []
    seen: set[tuple[str, str]] = set()
    skipped: dict[str, int] = {}

    def skip(why: str) -> None:
        skipped[why] = skipped.get(why, 0) + 1

    for p, ln in zip(pairs, stage1_lines):
        words = [mt for mt in iter_tokens(ln) if mt.group(2).strip()]
        if len(words) != 1:
            skip("multi_token")
            continue
        units = words[0].group(2).split()
        if sum(u.startswith("^") for u in units) > 1:
            skip("multi_phrase")
            continue
        rd = mcorpus_reading(ln)
        if morae(rd) != morae(kata2hira(p.reading)):
            skip("mora_mismatch")
            continue
        lab = label_sentence(ln, {(token_surface(words[0].group(1)), rd): p.label}, rules)
        if (p.page, lab) in seen:
            continue
        seen.add((p.page, lab))
        if has_l1(lab):
            skip("l1")
            continue
        lines.append(lab)
    return lines, skipped


# ---------------------------------------------------------------- 実行
def keihan_args(keihan_model: str | None, mode: str | None) -> list[str]:
    """mecari_analyze_main の京阪の引数。2 段目のモデルは two_stage（mode 未指定でモデルありも同じ）だけに渡す。"""
    if mode is not None and mode not in KEIHAN_MODES:
        raise ValueError(f"京阪のモードが違う: {mode}")
    if mode is None and not keihan_model:
        raise ValueError("2 段目のモデルか京阪のモードが要る")
    if (mode in (None, "two_stage")) != bool(keihan_model):
        raise ValueError("2 段目のモデルは two_stage のときだけ（two_stage では必須）")
    args = [f"--keihan_accent_model={keihan_model}"] if keihan_model else []
    return args + ([f"--keihan_mode={mode}"] if mode else [])


def run_keihan(sentences: list[str], stage1_model: str, keihan_model: str | None = None, mode: str | None = None,
               bin_dir: str = DEFAULT_BIN_DIR, output_format: str = "mcorpus") -> tuple[list[str] | str, dict[int, str]]:
    """京阪式で解析する（2 段構成、変換器のモード、規則表）。mcorpus なら 1 行 1 文のリスト、ltsv なら全文の文字列。
    予備に落ちた文（2 段構成のときだけ）も返す。"""
    with tempfile.TemporaryDirectory() as td:
        inp, out = os.path.join(td, "in.txt"), os.path.join(td, "out")
        with open(inp, "w", encoding="utf-8") as f:
            f.write("\n".join(s.replace("\n", " ") for s in sentences) + "\n")
        env = dict(os.environ, RUNFILES_DIR=os.path.join(bin_dir, "mecari_analyze_main.runfiles"))
        p = subprocess.run(
            [os.path.join(bin_dir, "mecari_analyze_main"), f"--model={stage1_model}",
             *keihan_args(keihan_model, mode), f"--input={inp}", "--input_format=plain",
             f"--output_format={output_format}", f"--output={out}", "--stderrthreshold=1"],
            check=True, env=env, capture_output=True, text=True)
        with open(out, encoding="utf-8") as f:
            text = f.read()
    fb = parse_fallbacks(p.stderr)
    if output_format == "mcorpus":
        return _split_output(text, len(sentences)), fb
    return text, fb


def run_two_stage(sentences: list[str], stage1_model: str, keihan_model: str, bin_dir: str = DEFAULT_BIN_DIR,
                  output_format: str = "mcorpus") -> tuple[list[str] | str, dict[int, str]]:
    """2 段構成で解析する（run_keihan の two_stage）。"""
    return run_keihan(sentences, stage1_model, keihan_model, None, bin_dir, output_format)


def predict_keihan_words(pairs: list[Pair], stage1_model: str, keihan_model: str | None,
                         bin_dir: str = DEFAULT_BIN_DIR, mode: str | None = None) -> tuple[dict[str, str], dict]:
    lines, fb = run_keihan([p.page for p in pairs], stage1_model, keihan_model, mode, bin_dir)
    pred = {}
    stat = {"no_output": 0, "multi_phrase": 0, "fallback": len(fb)}
    for p, ln in zip(pairs, lines):
        lab = keihan_label_from_mcorpus_line(ln)
        ph, _ = parse_mcorpus_line(ln)
        stat["multi_phrase"] += len(ph) > 1
        if lab is None:
            stat["no_output"] += 1
            continue
        pred[word_key(p)] = lab
    return pred, stat


def _word_cmd(a: argparse.Namespace) -> None:
    d = a.data_dir
    pairs = read_pairs_tsv(f"{d}/wiktionary/pairs.tsv")
    split = read_split(f"{d}/wiktionary/split.tsv")
    heldout = [p for p in pairs if split[p.reading] == "heldout"]
    gold = {word_key(p): p.label for p in heldout}
    pred, stat = predict_keihan_words(heldout, a.model, a.keihan_model, a.bin_dir, a.keihan_mode)
    s = word_accuracy(pred, gold)
    res = {"full": s.full, "register": s.register, "nucleus": s.nucleus, "n": s.n, **stat}
    print(json.dumps(res, ensure_ascii=False))
    if a.out:
        with open(a.out, "w", encoding="utf-8") as f:
            f.write("page\treading\tgold\tpred\n")
            for p in heldout:
                f.write(f"{p.page}\t{p.reading}\t{p.label}\t{pred.get(word_key(p), '')}\n")


def _struct_cmd(a: argparse.Namespace) -> None:
    rows = [json.loads(ln) for ln in open(a.eval_jsonl, encoding="utf-8") if ln.strip()]
    sents = [r["text"] for r in rows]
    mc, fb = run_keihan(sents, a.model, a.keihan_model, a.keihan_mode, a.bin_dir, "mcorpus")
    lt, fb2 = run_keihan(sents, a.model, a.keihan_model, a.keihan_mode, a.bin_dir, "ltsv")
    r = structural_checks(mc, lt, fb)
    r["fallback_ltsv_run"] = len(fb2)
    r["fallback_sentences"] = {rows[i - 1]["id"]: why for i, why in sorted(fb.items())}
    print(json.dumps(r, ensure_ascii=False))
    if a.out:
        with open(a.out, "w", encoding="utf-8") as f:
            for row, line in zip(rows, mc):
                f.write(f"{row['id']}\t{row['text']}\t{line}\n")


def _read_pairs_and_split(a: argparse.Namespace):
    pairs = read_pairs_tsv(f"{a.data_dir}/wiktionary/pairs.tsv")
    split = read_split(f"{a.data_dir}/wiktionary/split.tsv")
    return pairs, split


def _baselines_cmd(a: argparse.Namespace) -> None:
    """heldout の語で B0 / B0′ / 教師（規則）/ 教師′（変換器）を測る。"""
    from .converter import Converter
    from .evaluate import baseline_b0, predict_tokyo, run_public_model
    from .rules import read_rules_tsv
    from .silver import load_lexicon

    pairs, split = _read_pairs_and_split(a)
    heldout = [p for p in pairs if split[p.reading] == "heldout"]
    gold = {word_key(p): p.label for p in heldout}
    rules = read_rules_tsv(f"{a.data_dir}/rules/tokyo_to_keihan.tsv")
    lines = run_public_model([p.page for p in heldout], a.model, a.bin_dir)
    pred_tokyo, _ = predict_tokyo(heldout, a.model, a.bin_dir)
    lex = load_lexicon(a.dic, {r for r, s in split.items() if s == "heldout"})
    goshu = {}
    for path in a.goshu:
        for ln in open(path, encoding="utf-8"):
            sf, rd, g = ln.rstrip("\n").split("\t")
            goshu[(sf, rd)] = g
    conv = Converter.load(a.converter)
    res = {}
    runs = [("B0", baseline_b0(heldout, rules, pred_tokyo)),
            ("B0_converter", converter_word_labels(heldout, lines, conv)),
            ("teacher_rules", teacher_word_labels(heldout, lines, lex, rules, goshu or None)),
            ("teacher_converter", teacher_word_labels(heldout, lines, lex, rules, goshu or None, conv))]
    if a.converter_cpp:
        # E2c: C++ に移した変換器（特徴は表層・読み・拍数・東京の核だけ）を B0′ と同じ入力に当てる
        runs.append(("B0_converter_cpp", converter_word_labels(heldout, lines, Converter.load(a.converter_cpp))))
    for name, pred in runs:
        s = word_accuracy(pred, gold)
        res[name] = {"full": s.full, "register": s.register, "nucleus": s.nucleus, "n": s.n}
    print(json.dumps(res, ensure_ascii=False))


# ---------------------------------------------------------------- C++ と Python の文単位の突き合わせ（E2c）
def sentence_parity(stage1_lines: list[str], cpp_lines: list[str], conv, table: dict[str, bool],
                    fallback: frozenset[str], tagger=None, info=None, n_examples: int = 5) -> dict:
    """C++ の変換器のモードの出力（cpp_lines）を、同じ 1 段目の出力（stage1_lines）に当てた Python の付け方と比べる。

    - python_cpp: C++ と同じ手順の Python 版（`converter_cpp.cpp_label_sentence`）。一致しなければ移植の誤り。
    - mecab: silver.label_sentence の変換器のモード（同じ変換器、辞書なし、機能語は文脈の中の MeCab、
      漢語 2 字の例外は MeCab の語種）。違いは、機能語の判定（function_word）か漢語 2 字の例外（goshu）に分ける。"""
    from .converter_cpp import _no_info, cpp_label_sentence
    from .silver import label_sentence

    if tagger is None:
        from .converter import mecab_nodes as tagger
    if info is None:
        from .converter import mecab_info as info
    if len(stage1_lines) != len(cpp_lines):
        raise ValueError(f"行数が違う: {len(stage1_lines)} と {len(cpp_lines)}")
    r = {"n": len(cpp_lines), "same_as_python_cpp": 0, "same_as_mecab": 0, "differences": {}, "examples": {}}

    def note(kind, i, s1, cpp, other):
        r["differences"][kind] = r["differences"].get(kind, 0) + 1
        ex = r["examples"].setdefault(kind, [])
        if len(ex) < n_examples:
            ex.append({"i": i, "stage1": s1, "cpp": cpp, "mecab": other})

    for i, (s1, cpp) in enumerate(zip(stage1_lines, cpp_lines), 1):
        py = cpp_label_sentence(s1, conv, table, fallback)
        if py == cpp:
            r["same_as_python_cpp"] += 1
        else:
            note("cpp_python_mismatch", i, s1, cpp, py)
        mecab = label_sentence(s1, {}, {}, None, conv, info=info, tagger=tagger)
        if mecab == cpp:
            r["same_as_mecab"] += 1
            continue
        no_goshu = label_sentence(s1, {}, {}, None, conv, info=_no_info, tagger=tagger)
        note("function_word" if no_goshu != py else "goshu", i, s1, cpp, mecab)
    return r


def _parity_cmd(a: argparse.Namespace) -> None:
    from .converter import Converter
    from .silver import load_function_words, read_function_surfaces

    def lines(path):
        with open(path, encoding="utf-8") as f:
            return [ln.rstrip("\n") for ln in f if ln.strip()]

    r = sentence_parity(lines(a.stage1), lines(a.cpp), Converter.load(a.converter),
                        read_function_surfaces(a.function_surfaces), load_function_words(a.function_words))
    out = json.dumps(r, ensure_ascii=False, indent=1)
    if a.out:
        with open(a.out, "w", encoding="utf-8") as f:
            f.write(out + "\n")
    print(json.dumps({k: r[k] for k in ("n", "same_as_python_cpp", "same_as_mecab", "differences")},
                     ensure_ascii=False))


def _ablation_cmd(a: argparse.Namespace) -> None:
    """E2 の比較実験の語の行（train 側の正解ラベル）を書く。"""
    from .evaluate import run_public_model
    from .rules import read_rules_tsv

    pairs, split = _read_pairs_and_split(a)
    train = [p for p in pairs if split[p.reading] == "train"]
    rules = read_rules_tsv(f"{a.data_dir}/rules/tokyo_to_keihan.tsv")
    lines, skipped = gold_word_lines(train, run_public_model([p.page for p in train], a.model, a.bin_dir), rules)
    with open(a.out, "w", encoding="utf-8") as f:
        f.writelines(ln + "\n" for ln in lines)
    print(json.dumps({"train_pairs": len(train), "lines": len(lines), "skipped": skipped}, ensure_ascii=False))


def main(argv: list[str] | None = None) -> None:
    ap = argparse.ArgumentParser(prog="keihan-e2-eval")
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name, fn, hlp in (("word", _word_cmd, "heldout 語の語単位の正解率（2 段構成）"),
                          ("struct", _struct_cmd, "評価文での構造の検査（L1・式の一貫性・高低列・予備の数）")):
        p = sub.add_parser(name, help=hlp)
        p.add_argument("--model", required=True, help="1 段目の公開モデル")
        p.add_argument("--keihan-model", default=None, help="2 段目の京阪モデル（two_stage のとき）")
        p.add_argument("--keihan-mode", default=None, choices=list(KEIHAN_MODES),
                       help="converter / rules は 2 段目なし。未指定は 2 段構成（--keihan-model が要る）")
        p.add_argument("--bin-dir", default=DEFAULT_BIN_DIR, help="mecari_analyze_main（A7 以降）のあるディレクトリ")
        p.add_argument("--out")
        p.set_defaults(fn=fn)
        if name == "word":
            p.add_argument("--data-dir", default=DEFAULT_DATA_DIR)
        else:
            p.add_argument("--eval-jsonl", default=os.path.join(DEFAULT_DATA_DIR, "eval", "claude_eval_sentences.jsonl"))
    b = sub.add_parser("baselines", help="heldout の語で B0 / B0′ / 教師 / 教師′")
    b.add_argument("--model", required=True, help="1 段目の公開モデル")
    b.add_argument("--bin-dir", default=DEFAULT_BIN_DIR)
    b.add_argument("--data-dir", default=DEFAULT_DATA_DIR)
    b.add_argument("--dic", required=True, help="B3 の辞書（Wiktionary 由来の行を教師の辞書に使う）")
    b.add_argument("--converter", required=True)
    b.add_argument("--goshu", action="append", default=[], help="表層<TAB>読み<TAB>語種 の TSV（教師の規則モード用）")
    b.add_argument("--converter-cpp", default=None, help="C++ に移した変換器（converter_cpp.json）。B0_converter_cpp を足す")
    b.set_defaults(fn=_baselines_cmd)
    rd = os.path.join(DEFAULT_DATA_DIR, "rules")
    q = sub.add_parser("parity", help="C++ の変換器のモードの出力を Python の付け方と文単位で比べる（E2c）")
    q.add_argument("--stage1", required=True, help="1 段目（公開モデル）の mcorpus")
    q.add_argument("--cpp", required=True, help="同じ文の C++ の変換器のモードの mcorpus（--keihan_mode=converter）")
    q.add_argument("--converter", default=os.path.join(rd, "converter_cpp.json"))
    q.add_argument("--function-surfaces", default=os.path.join(rd, "function_surfaces.tsv"))
    q.add_argument("--function-words", default=os.path.join(rd, "function_words.txt"))
    q.add_argument("--out", help="違いの例を含む JSON")
    q.set_defaults(fn=_parity_cmd)
    c = sub.add_parser("ablation-lines", help="E2 の比較実験: train 側の正解の語を 1 語 1 行の mcorpus にする")
    c.add_argument("--model", required=True)
    c.add_argument("--bin-dir", default=DEFAULT_BIN_DIR)
    c.add_argument("--data-dir", default=DEFAULT_DATA_DIR)
    c.add_argument("--out", required=True)
    c.set_defaults(fn=_ablation_cmd)
    a = ap.parse_args(argv)
    a.fn(a)


if __name__ == "__main__":
    main(sys.argv[1:])
