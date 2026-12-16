# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""銀コーパスの付与器。公開モデル（東京アクセント）の mcorpus 1 文を京阪の記法（^ / ^L / !）に書き換える。

B4 の `convert_mcorpus_to_keihan`（B0/B1）との違い:
  - 句頭語（句の最初の語）の型を辞書（lexicon）から先に引き、あればその語の型を句全体の型にする。
    辞書に無いときは規則表（拍数区分 x 東京の型）で引く。B0/B1 は「1 語だけで 1 句をなす語」のときだけ辞書を引いた。
  - 式保存: 2 語以上からなる句（複合語・語＋付属語）で辞書に句頭語が無いとき、句全体を規則で引いて核を決めるが、
    式（高始まり／低始まり）は前部（句頭語だけ）を規則で引いた式を使う。
  - 例外: 句の表層がちょうど漢字 2 字で、その語の語種（UniDic の goshu）が「漢」の句は、前部と後部に分けず 1 語として
    扱う（式保存をしない）。語種が和・混など、または不明のときは複合語として式保存する。
辞書は (表層, 読み) -> ラベル。`load_lexicon` は Wiktionary 由来（keihan_src:rule でない）の行だけを取り、
heldout の読みは Wiktionary の値であっても除く。
"""
from __future__ import annotations

import collections
import functools
import re
from pathlib import Path

from .evaluate import _UNDERSCORE, DEFAULT_DATA_DIR, _insert_nucleus, _label_to_marks, iter_tokens, split_prefix, token_surface
from .rules import DEFAULT_LABEL, Rules, mora_bucket, tokyo_type
from .wiktionary import kata2hira, morae

# 無音の単位（sil-s、sil-m など）。アクセントが無く、句・拍・読みに入れない（C++ はアクセントの無い部分を句に入れない）
_SILENCE = re.compile(r"^sil-")


def is_silence_unit(unit: str) -> bool:
    """mcorpus の単位（^ を除く前のもの）が、句頭でない無音の単位か。"""
    return not unit.startswith("^") and bool(_SILENCE.match(unit))

Lexicon = dict[tuple[str, str], str]

_KANJI2 = re.compile(r"^[一-鿿々]{2}$")


def _rule(rules: Rules, m: int, nuc: int) -> str:
    t = tokyo_type(m, nuc) if m else None
    return DEFAULT_LABEL if t is None else rules.get((mora_bucket(m), t), DEFAULT_LABEL)


def load_lexicon(ltsv: str | Path, heldout_readings: set[str] | frozenset[str] = frozenset()) -> Lexicon:
    """B3 の注釈付き辞書から (表層, 読み) -> ラベルを作る。Wiktionary 由来のみ、heldout の読みは除外。

    同じ (表層, 読み) でラベルが割れるものは入れない。"""
    votes: dict[tuple[str, str], set[str]] = collections.defaultdict(set)
    with open(ltsv, encoding="utf-8") as f:
        for ln in f:
            if "keihan_accent:" not in ln or "keihan_src:rule" in ln:
                continue
            d = dict(c.split(":", 1) for c in ln.rstrip("\n").split("\t") if ":" in c)
            lab = d.get("keihan_accent")
            reading = d.get("pron", "").split("_")[0]
            if not lab or lab == "L1" or not reading or reading in heldout_readings:
                continue
            votes[(d.get("surface", ""), reading)].add(lab)
    return {k: next(iter(v)) for k, v in votes.items() if len(v) == 1}


def build_goshu_table(surfaces, dicdir: str | None = None) -> dict[tuple[str, str], str]:
    """2 字の (表層, 読み) ごとの語種（UniDic の goshu、f[12]: 和・漢・外・混・固・記号 など）を MeCab で引く。

    表層を単独で解析し、1 語（1 ノード）として解析されたものだけを表に入れる。MeCab と UniDic の辞書が要る
    （unidic-lite の sys.dic で確認済み）。解析できない・複数語に割れるものは表に入れない（= 不明）。"""
    import MeCab

    tagger = MeCab.Tagger(f"-d {dicdir}" if dicdir else "")
    out: dict[tuple[str, str], str] = {}
    for sf in surfaces:
        nodes = []
        node = tagger.parseToNode(sf)
        while node:
            if node.surface:
                nodes.append(node)
            node = node.next
        if len(nodes) == 1:
            f = nodes[0].feature.split(",")
            if len(f) > 12:
                out[(sf, kata2hira(f[9]))] = f[12]
    return out


FUNCTION_POS = {"助詞", "助動詞"}
FUNCTION_WORDS_TXT = Path(DEFAULT_DATA_DIR) / "rules" / "function_words.txt"
_HIRA = re.compile(r"^[ぁ-ゖー]+$")


def build_function_words(dic_ltsv: str | Path) -> list[str]:
    """閉じた機能語のリスト: UniDic の辞書（LTSV）で、助詞か助動詞の項目を 1 つでも持つ平仮名だけの表層。
    MeCab のノードの境界が 1 段目のトークンと合わないときの予備にだけ使う。"""
    out = set()
    with open(dic_ltsv, encoding="utf-8") as f:
        for ln in f:
            d = dict(c.split(":", 1) for c in ln.rstrip("\n").split("\t") if ":" in c)
            s = d.get("surface", "")
            if _HIRA.match(s) and d.get("pos", "").split(",")[0] in FUNCTION_POS:
                out.add(s)
    return sorted(out)


@functools.lru_cache(maxsize=4)
def load_function_words(path: str | Path = FUNCTION_WORDS_TXT) -> frozenset[str]:
    with open(path, encoding="utf-8") as f:
        return frozenset(ln.rstrip("\n") for ln in f if ln.strip() and not ln.startswith("#"))


def function_token_mask(pieces: list[tuple[str, str]], tagger, fallback: frozenset[str]) -> list[bool]:
    """各トークンが機能語（助詞・助動詞）か。pieces は (前に付く記号, 表層) の列で、つないだ文を tagger
    （文 -> [(表層, 品詞)]）で文脈の中で解析する。トークンの両端がノードの境界と合えば、そのノードが全部
    助詞・助動詞のときに機能語。合わなければ閉じたリスト（fallback）に表層があるかで決める。"""
    text = ""
    spans = []
    for lead, sf in pieces:
        text += lead
        spans.append((len(text), len(text) + len(sf), sf))
        text += sf
    nodes = []
    pos = 0
    for surf, p in tagger(text):
        i = text.find(surf, pos)
        if i < 0:
            continue
        nodes.append((i, i + len(surf), p))
        pos = i + len(surf)
    mask = []
    for s, e, sf in spans:
        if s == e:
            mask.append(False)
            continue
        cov = [n for n in nodes if n[0] < e and n[1] > s]
        if cov and cov[0][0] == s and cov[-1][1] == e:
            mask.append(all(n[2] in FUNCTION_POS for n in cov))
        else:
            mask.append(sf in fallback)
    return mask


# ---------------------------------------------------------------- 表層だけで決める機能語の表（E2c）
# 公開モデル（1 段目）の出力には品詞が無い。C++ の変換器のモードは、句の中のトークンが機能語かを表層だけで決める:
# 表（function_surfaces.tsv）にあればその値、無ければ閉じたリスト（function_words.txt）にあるか。
# 表は、1 段目の出力の句の中のトークン（句頭でないもの）を文脈の中の MeCab で判定した結果の多数決のうち、
# 閉じたリストと食い違うものだけを持つ。
FUNCTION_SURFACES_TSV = Path(DEFAULT_DATA_DIR) / "rules" / "function_surfaces.tsv"


def function_surface_counts(stage1_lines, tagger, fallback: frozenset[str]) -> dict[str, list[int]]:
    """表層 -> [機能語と判定された回数, 回数]。1 段目の mcorpus の各行で、句頭でない（読みが ^ で始まる部分を
    持たない）2 つ目以降のトークンだけを数える。判定は function_token_mask（文脈の中の MeCab）。"""
    counts: dict[str, list[int]] = {}
    for line in stage1_lines:
        toks = [(mt.group(1), mt.group(2).split()) for mt in iter_tokens(line)]
        mask = function_token_mask([split_prefix(p) for p, _ in toks], tagger, fallback)
        for i, (p, units) in enumerate(toks):
            if i == 0 or not units or any(u.startswith("^") for u in units):
                continue
            c = counts.setdefault(token_surface(p), [0, 0])
            c[0] += mask[i]
            c[1] += 1
    return counts


def binomial_p_one_sided(f: int, t: int) -> float:
    """t 回中 f 回が機能語のとき、多数の側（max(f, t - f) 回）以上が出る確率（片側の正確な二項検定、p = 0.5）。"""
    import math

    k = max(f, t - f)
    return sum(math.comb(t, i) for i in range(k, t + 1)) / 2 ** t


FUNCTION_TABLE_ALPHA = 0.05


def build_function_surface_table(counts: dict[str, list[int]], fallback: frozenset[str],
                                 alpha: float = FUNCTION_TABLE_ALPHA) -> dict[str, tuple[bool, int, int]]:
    """閉じたリスト（UniDic の品詞から作った function_words.txt）を上書きする表層だけを残す。
    上書きは、多数の側が閉じたリストと違い、かつ 0.5 に対する片側の正確な二項検定で p < alpha のときだけ（E2c 修正 1。
    それまでは 2 回以上の多数決で、ねん 3/8・はっ 0/2 のような根拠の弱い上書きがあった）。
    表層 -> (機能語か, 機能語の回数, 回数)。"""
    out = {}
    for sf, (f, t) in counts.items():
        if t == 0 or 2 * f == t:
            continue
        is_func = 2 * f > t
        if is_func != (sf in fallback) and binomial_p_one_sided(f, t) < alpha:
            out[sf] = (is_func, f, t)
    return dict(sorted(out.items()))


def write_function_surfaces(table: dict[str, tuple[bool, int, int]], path: str | Path, source: str) -> None:
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(f"# {source}\n")
        f.write("surface\tfunction\tn_function\tn_total\n")
        for sf, (is_func, nf, nt) in sorted(table.items()):
            f.write(f"{sf}\t{int(is_func)}\t{nf}\t{nt}\n")


@functools.lru_cache(maxsize=4)
def read_function_surfaces(path: str | Path = FUNCTION_SURFACES_TSV) -> dict[str, bool]:
    out = {}
    with open(path, encoding="utf-8") as f:
        for ln in f:
            if ln.startswith("#") or ln.startswith("surface\t") or not ln.strip():
                continue
            sf, func = ln.rstrip("\n").split("\t")[:2]
            out[sf] = func == "1"
    return out


def surface_function_mask(table: dict[str, bool], fallback: frozenset[str]):
    """pieces（(前に付く記号, 表層) の列）-> 機能語かの列。表層だけで決める（C++ と同じ判定）。"""
    def mask(pieces: list[tuple[str, str]]) -> list[bool]:
        return [table[sf] if sf in table else sf in fallback for _, sf in pieces]
    return mask


def label_sentence(stage1_mcorpus_line: str, lexicon: Lexicon, rules: Rules,
                   goshu: dict | None = None, converter=None, info=None, tagger=None, function_mask=None) -> str:
    """goshu: (表層, 読み) または 表層 -> 語種。漢語 2 字の例外は goshu[句の表層] == "漢" のときだけ。不明なら複合語扱い。

    converter（`converter.Converter`）を渡すと、規則表の代わりに変換器でラベルを決める（E2b）。info は表層 ->
    `converter.WordInfo`（既定は `converter.mecab_info`）。変換器は語で学習しているので、句の先頭から最初の助詞・助動詞
    の手前までの内容語の部分に当てる。助詞・助動詞かは、文全体を tagger（既定は `converter.mecab_nodes`、
    unidic-lite）で文脈の中で解析して決める（`function_token_mask`。単独で解析すると が・て・で が接続詞になる）。
    function_mask（pieces -> 機能語かの列。`surface_function_mask` など）を渡すと、tagger の代わりにそれで決める（E2c）。東京の核が内容語より後ろにあるときは
    核の位置を東京のまま残し、式だけを内容語に当てた変換器から取る。辞書（lexicon）が先、式保存・漢語 2 字の例外は規則のときと同じ。"""
    if converter is not None and info is None:
        from .converter import mecab_info as info
    if converter is not None and tagger is None and function_mask is None:
        from .converter import mecab_nodes as tagger
    toks = []  # (prefix, [unit])
    pos_end = 0
    for mt in iter_tokens(stage1_mcorpus_line):
        units = []
        for u in mt.group(2).split():
            new = False
            if u.startswith("^L"):
                u, new = u[2:], True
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
            units.append({"text": u, "new": new, "bang": bang, "head": head, "nuc": nuc,
                          "silence": not new and bool(_SILENCE.match(u)), "out": u})
        toks.append((mt.group(1), units))
        pos_end = mt.end()
    tail = stage1_mcorpus_line[pos_end:]

    phrases: list[list[tuple[int, int]]] = []
    for ti, (_, units) in enumerate(toks):
        for ui, u in enumerate(units):
            if u["silence"]:
                continue  # 無音の単位は句に入れない（出力はそのまま）
            if u["new"] or not phrases:
                phrases.append([])
            phrases[-1].append((ti, ui))

    def surface_of(ti: int) -> str:
        return token_surface(toks[ti][0])

    def n_accented(ti: int) -> int:
        """トークンのアクセントのある（無音でない）単位の数。トークン全体が句の中かはこれと比べる（C++ と同じ）。"""
        return sum(not u["silence"] for u in toks[ti][1])

    is_func = None  # 変換器のモードで、最初に要るときに文全体を 1 回だけ解析する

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
        tis = list(dict.fromkeys(ti for ti, _ in ph))
        first = tis[0]
        first_units = [toks[first][1][ui] for ti, ui in ph if ti == first]
        whole_first = len(first_units) == n_accented(first)
        first_reading = "".join(x["text"] for x in first_units)
        first_m = morae(first_reading)
        phrase_surface = "".join(surface_of(ti) for ti in tis)
        phrase_reading = "".join(toks[ti][1][ui]["text"] for ti, ui in ph)

        label = None
        if converter is not None:
            if is_func is None:
                pieces = [split_prefix(p) for p, _ in toks]
                is_func = (function_mask(pieces) if function_mask is not None
                           else function_token_mask(pieces, tagger, load_function_words()))
            label = _converter_label(toks, ph, tis, nuc, lexicon, goshu, converter, info, surface_of, is_func,
                                     n_accented)
        elif (len(tis) >= 2 and _KANJI2.match(phrase_surface)
                and goshu is not None
                and goshu.get((phrase_surface, phrase_reading), goshu.get(phrase_surface)) == "漢"):
            # 語種が漢の 2 字は 1 語として扱う（前部の式保存をしない）
            label = lexicon.get((phrase_surface, phrase_reading))
            if label is None:
                label = _rule(rules, m, nuc)
        else:
            if whole_first:
                label = lexicon.get((surface_of(first), first_reading))
            if label is None:
                label = _rule(rules, m, nuc)
                if len(tis) >= 2:
                    front_nuc = nuc if 0 < nuc <= first_m else 0
                    front = _rule(rules, first_m, front_nuc)
                    label = front[:1] + label[1:]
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
        body = " ".join(u["out"] for u in units)
        parts.append(f"{prefix}({body})")
    return "".join(parts) + tail


def keep_tokyo_nucleus_after_content_word(content_label: str, tokyo_nucleus: int) -> str:
    """東京の核が内容語より後ろにある句のラベル: 核の位置は東京のまま、式は内容語のラベルから。
    内容語の拍が 0 で核が 1 拍目のときに L1 にならないよう、そのときは H1 にする（C++ の
    `KeepTokyoNucleusAfterContentWord` と同じ）。"""
    register = content_label[:1]
    if register == "L" and tokyo_nucleus == 1:
        register = "H"
    return f"{register}{tokyo_nucleus}"


def _converter_label(toks, ph, tis, nuc, lexicon, goshu, converter, info, surface_of, is_func, n_accented) -> str:
    """変換器のモードでの句のラベル（label_sentence の中だけで使う）。"""
    def units_of(ti):
        return [toks[ti][1][ui] for t, ui in ph if t == ti]

    def reading_of(span):
        return "".join(u["text"] for ti in span for u in units_of(ti))

    def conv(span, m, n):
        sf = "".join(surface_of(ti) for ti in span)
        inf = info(sf)
        return converter.predict(sf, reading_of(span), m, n, inf.upos or "?", inf)

    first = tis[0]
    whole_first = len(units_of(first)) == n_accented(first)
    # 内容語の部分: 先頭から、2 つ目以降で最初の助詞・助動詞（そのトークンのアクセントのある全単位が句の中）の手前まで
    span = [first]
    for ti in tis[1:]:
        if len(units_of(ti)) == n_accented(ti) and is_func[ti]:
            break
        span.append(ti)
    span_m = morae(reading_of(span))
    if nuc > span_m:
        # 東京の核が内容語より後ろ（助動詞など）にある: 核の位置は東京のまま、式だけ内容語のラベルから取る。
        # 句全体に変換器を当てると、語で学んだ変換器が核を助詞の側へずらすため（E2b 修正 1）。
        return keep_tokyo_nucleus_after_content_word(
            _span_label(span, span_m, 0, first, whole_first, lexicon, goshu, info, surface_of, reading_of, conv), nuc)
    return _span_label(span, span_m, nuc, first, whole_first, lexicon, goshu, info, surface_of, reading_of, conv)


def _span_label(span, span_m, nuc, first, whole_first, lexicon, goshu, info, surface_of, reading_of, conv) -> str:
    """内容語の部分（span）のラベル。辞書が先、漢語 2 字の例外と式保存は規則のときと同じ。"""
    span_surface = "".join(surface_of(ti) for ti in span)
    span_reading = reading_of(span)
    if len(span) >= 2 and _KANJI2.match(span_surface):
        g = None
        if goshu is not None:
            g = goshu.get((span_surface, span_reading), goshu.get(span_surface))
        if g is None:
            g = info(span_surface).goshu
        if g == "漢":
            label = lexicon.get((span_surface, span_reading))
            return label if label is not None else conv(span, span_m, nuc)
    if whole_first:
        label = lexicon.get((surface_of(first), reading_of([first])))
        if label is not None:
            return label
    whole = conv(span, span_m, nuc)
    if len(span) < 2:
        return whole
    first_m = morae(reading_of([first]))
    front = conv([first], first_m, nuc if 0 < nuc <= first_m else 0)
    label = front[:1] + whole[1:]
    return whole if label == "L1" else label


def _stage1(chunk: list[str]) -> list[str]:
    from .evaluate import run_public_model

    return run_public_model(chunk)


def run_silver(sentences: list[str], lexicon: Lexicon, rules: Rules, workers: int = 8,
               chunk: int = 2000, goshu: dict | None = None, converter=None, info=None, tagger=None) -> list[str]:
    """文のリストに公開モデル（1 段目）→ label_sentence を適用する。CPU のみ、workers は 12 以下。
    converter を渡すと規則表の代わりに変換器を使う（label_sentence を参照）。"""
    from concurrent.futures import ProcessPoolExecutor

    workers = min(workers, 12)
    chunks = [sentences[i:i + chunk] for i in range(0, len(sentences), chunk)]
    if workers <= 1:
        stage1 = [ln for part in map(_stage1, chunks) for ln in part]
    else:
        with ProcessPoolExecutor(workers) as ex:
            stage1 = [ln for part in ex.map(_stage1, chunks) for ln in part]
    return [label_sentence(ln, lexicon, rules, goshu, converter, info, tagger) for ln in stage1]


def main(argv: list[str] | None = None) -> None:
    import argparse
    import json
    import os

    from .build_training_set import build_training_set
    from .evaluate import DEFAULT_DATA_DIR
    from .rules import read_rules_tsv

    ap = argparse.ArgumentParser(description="銀コーパス作成: 文 -> 公開モデル -> label_sentence -> 学習セット")
    ap.add_argument("--input", required=True, help="1 行 1 文のテキスト")
    ap.add_argument("--source", default="wikipedia")
    ap.add_argument("--dic", default="/root/keihan-work/dic_keihan.ltsv", help="注釈付き辞書（B3 の出力）")
    ap.add_argument("--goshu", default=None, help="表層<TAB>読み<TAB>語種 の TSV（build_goshu_table の出力）")
    ap.add_argument("--data-dir", default=DEFAULT_DATA_DIR)
    ap.add_argument("--out", required=True, help="出力ディレクトリ（train.jsonl, manifest.json）")
    ap.add_argument("--workers", type=int, default=8)
    a = ap.parse_args(argv)
    from .evaluate import default_model

    try:
        default_model()  # 1 段目の公開モデル（環境変数 KEIHAN_PUBLIC_MODEL）を、重い処理の前に確かめる
    except RuntimeError as e:
        ap.error(str(e))
    os.environ.setdefault("OMP_NUM_THREADS", "1")
    rules = read_rules_tsv(os.path.join(a.data_dir, "rules", "tokyo_to_keihan.tsv"))
    heldout = set()
    with open(os.path.join(a.data_dir, "wiktionary", "split.tsv"), encoding="utf-8") as f:
        next(f)
        for ln in f:
            r, s = ln.rstrip("\n").split("\t")
            if s == "heldout":
                heldout.add(r)
    lex = load_lexicon(a.dic, heldout)
    sents = [ln.strip() for ln in open(a.input, encoding="utf-8") if ln.strip()]
    goshu = None
    if a.goshu:
        goshu = {}
        for ln in open(a.goshu, encoding="utf-8"):
            sf, rd, g = ln.rstrip("\n").split("\t")
            goshu[(sf, rd)] = g
    labeled = run_silver(sents, lex, rules, a.workers, goshu=goshu)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    tmp = out / f"_{a.source}.jsonl"
    with open(tmp, "w", encoding="utf-8") as f:
        for t, m in zip(sents, labeled):
            f.write(json.dumps({"text": t, "source": a.source, "mcorpus": m}, ensure_ascii=False) + "\n")
    man = build_training_set([tmp], out)
    print(json.dumps(man.to_json(), ensure_ascii=False), "lexicon:", len(lex))


if __name__ == "__main__":
    main()
