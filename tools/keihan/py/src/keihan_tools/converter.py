# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""東京式の核から京阪式ラベル（上野式）への変換器（多項ロジスティック回帰）。

B2 の多数決規則表（拍数の区分 x 東京の型）の置き換え。Wiktionary の train 側の対だけで学習する
（heldout は学習にも設定の選択にも使わない）。設定は train 側の読みでまとめた 5 分割交差検証で選ぶ。

特徴（level ごとに足していく。名前は sklearn の DictVectorizer と同じ "キー=値"）:
  0: bt（拍数の区分|東京の型。規則表と同じ情報）
  1: 拍数（6 で頭打ち）、東京の核、拍数|型、末尾からの核の位置、最初と最後の拍、2 拍目と核の次の拍（核の位置の 1 つ後ろ）が特殊拍か（spnuc）、
     文字種、品詞（UniDic の第 1 階層）
  2: MeCab（unidic-lite）で表層だけを解析したときのノード数、1 ノードならその語種と品詞
  3: 最初と最後の漢字、組み合わせ（最初の漢字|bt、語種|bt、品詞|bt、最初の拍|bt）

C++ に移せる特徴（E2c。level は "c1" などの文字列）。1 段目（公開モデル）の出力と C++ の側にあるもの（表層・読み・
拍数・東京の核）だけを使う。公開モデルの出力には品詞が無いので品詞も使わない（pos と info は渡しても見ない）:
  c1: level 1 から品詞を除いたもの
  c2: c1 + 最初と最後の漢字、最初の漢字|bt、最初の拍|bt（level 3 から MeCab と品詞の特徴を除いたもの）
  c3: c2 + 表層の末尾の字（send: 平仮名ならその字、他は文字種）、send|bt

学習は scikit-learn（任意の依存。dependency group "converter"）。推論は保存した重み（JSON）だけで動き、
scikit-learn は要らない。MeCab の情報（WordInfo）は呼び出し側が渡す（`mecab_info`）。
出力は必ず上野式として正しいラベル（L1 でない、核が拍数以下）。最高点のラベルが正しくなければ次点を使う。
"""
from __future__ import annotations

import functools
import json
import random
import re
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable, Iterable, Sequence

from .rules import DEFAULT_LABEL, mora_bucket, tokyo_type
from .wiktionary import SMALL, Pair, morae

FORMAT = "keihan-converter/1"
LEVELS = (0, 1, 2, 3)
CPP_LEVELS = ("c1", "c2", "c3")
Level = int | str
SPECIAL = {"ー", "ん", "っ", "い", "う"}


@dataclass(frozen=True)
class WordInfo:
    """表層を MeCab で単独に解析した結果。nnodes はノード数（3 で頭打ちにするのは特徴の側）。"""
    nnodes: int
    goshu: str  # 1 ノードのときの語種（和・漢・外・混・固 など）。複数なら "multi"、解析できなければ "none"
    upos: str  # 1 ノードのときの品詞の第 1 階層。それ以外は ""


InfoFn = Callable[[str], WordInfo]


def moras(reading: str) -> list[str]:
    out: list[str] = []
    for c in reading:
        if c in SMALL and out:
            out[-1] += c
        else:
            out.append(c)
    return out


def _script(c: str) -> str:
    if "一" <= c <= "鿿" or c == "々":
        return "K"
    if "ぁ" <= c <= "ゟ":
        return "h"
    if "ァ" <= c <= "ヿ":
        return "k"
    return "o"


def cpp_features(surface: str, reading: str, m: int, acc: int, level: str) -> dict[str, str]:
    """C++ に移せる特徴（c1 / c2 / c3）。生成する C++（`converter_cpp`）と同じ順に作る（点を足す順も同じにするため）。"""
    if level not in CPP_LEVELS:
        raise ValueError(f"C++ 向けの特徴の種類ではない: {level}")
    f = features(surface, reading, m, acc, "", WordInfo(0, "none", ""), 1)
    del f["pos"]
    if level == "c1":
        return f
    bt = f["bt"]
    ks = [c for c in surface if _script(c) == "K"]
    if ks:
        f["k0"] = ks[0]
        f["kl"] = ks[-1]
        f["k0_bt"] = f"{ks[0]}|{bt}"
    f["first_bt"] = f"{f['first']}|{bt}"
    if level == "c2":
        return f
    last = surface[-1:]
    f["send"] = (last if _script(last) == "h" else _script(last)) if last else ""
    f["send_bt"] = f"{f['send']}|{bt}"
    return f


def features(surface: str, reading: str, m: int, acc: int, pos: str, info: WordInfo | None,
             level: Level = 3) -> dict[str, str]:
    if isinstance(level, str):
        return cpp_features(surface, reading, m, acc, level)
    t = tokyo_type(m, acc) if m else None
    bt = f"{mora_bucket(m)}|{t or 'bad'}"
    f = {"bt": bt}
    if level == 0:
        return f
    ms = moras(reading)
    f.update({
        "m": str(min(m, 6)),
        "acc": str(min(acc, 6)),
        "mt": f"{min(m, 6)}|{t or 'bad'}",
        "fromend": str(m - acc if acc else -1),
        "first": ms[0] if ms else "",
        "last": ms[-1] if ms else "",
        "sp2": str(len(ms) > 1 and ms[1] in SPECIAL),
        "spnuc": str(0 < acc < len(ms) and ms[acc] in SPECIAL) if acc else "na",
        "scr": "".join(sorted({_script(c) for c in surface})),
        "pos": pos or "?",
    })
    if level == 1:
        return f
    f["nnodes"] = str(min(info.nnodes, 3))
    f["goshu"] = info.goshu
    if info.upos:
        f["upos"] = info.upos
    if level == 2:
        return f
    ks = [c for c in surface if _script(c) == "K"]
    if ks:
        f["k0"] = ks[0]
        f["kl"] = ks[-1]
        f["k0_bt"] = f"{ks[0]}|{bt}"
    f["goshu_bt"] = f"{info.goshu}|{bt}"
    f["pos_bt"] = f"{f['pos']}|{bt}"
    f["first_bt"] = f"{f['first']}|{bt}"
    return f


_LABEL = re.compile(r"^([HL])(\d+)$")


def valid_label(label: str, m: int) -> bool:
    mt = _LABEL.match(label)
    if not mt:
        return False
    n = int(mt.group(2))
    return n <= max(m, 0) and not (mt.group(1) == "L" and n == 1)


@dataclass
class Converter:
    level: Level
    classes: list[str]
    intercept: list[float]
    weights: dict[str, list[float]] = field(default_factory=dict)

    def scores(self, feats: dict[str, str]) -> list[float]:
        s = list(self.intercept)
        for k, v in feats.items():
            w = self.weights.get(f"{k}={v}")
            if w is not None:
                for i, x in enumerate(w):
                    s[i] += x
        return s

    def predict(self, surface: str, reading: str, m: int, acc: int, pos: str, info: WordInfo | None) -> str:
        s = self.scores(features(surface, reading, m, acc, pos, info, self.level))
        for i in sorted(range(len(s)), key=lambda i: (-s[i], i)):
            if valid_label(self.classes[i], m):
                return self.classes[i]
        return DEFAULT_LABEL

    def save(self, path: str | Path, meta: dict | None = None) -> None:
        d = {"format": FORMAT, "level": self.level, "classes": self.classes, "intercept": self.intercept,
             "weights": dict(sorted(self.weights.items())), "meta": meta or {}}
        Path(path).write_text(json.dumps(d, ensure_ascii=False, indent=0) + "\n", encoding="utf-8")

    @classmethod
    def load(cls, path: str | Path) -> "Converter":
        d = json.loads(Path(path).read_text(encoding="utf-8"))
        if d.get("format") != FORMAT:
            raise ValueError(f"変換器の形式が違う: {d.get('format')}")
        return cls(d["level"], d["classes"], d["intercept"], d["weights"])


def _round(x: float) -> float:
    return round(float(x), 6) + 0.0  # -0.0 を 0.0 に


def _info_of(info: InfoFn | None, level: Level, surface: str) -> WordInfo | None:
    """C++ 向けの特徴（文字列の level）は MeCab の情報を見ないので、info を呼ばない。"""
    return None if isinstance(level, str) or info is None else info(surface)


def fit_converter(pairs: Sequence[Pair], info: InfoFn | None, level: Level, C: float,
                  pos_of: Callable[[Pair], str] | None = None, seed: int = 0) -> Converter:
    """train 側の対で学習する。L1 の対は使わない。scikit-learn（lbfgs、決定的）が要る。"""
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression

    rows = [p for p in pairs if p.label != "L1"]
    X = [features(p.page, p.reading, p.morae, p.tokyo_acc, pos_of(p) if pos_of else "",
                  _info_of(info, level, p.page), level)
         for p in rows]
    y = [p.label for p in rows]
    vec = DictVectorizer(sort=True)
    # alpha = 1/C（sklearn 1.10 で C は非推奨。同じ結果になる）
    clf = LogisticRegression(alpha=1.0 / C, max_iter=10000, random_state=seed).fit(vec.fit_transform(X), y)
    classes = [str(c) for c in clf.classes_]
    names = vec.get_feature_names_out()
    coef = clf.coef_
    icpt = list(clf.intercept_)
    if len(classes) == 2:  # 2 クラスのときは 1 行だけ。クラス 0 を 0 点にする
        rows_w = [[0.0] * coef.shape[1], list(coef[0])]
        icpt = [0.0, icpt[0]]
    else:
        rows_w = [list(r) for r in coef]
    weights: dict[str, list[float]] = {}
    for j, name in enumerate(names):
        w = [_round(rows_w[i][j]) for i in range(len(classes))]
        if any(w):
            weights[str(name)] = w
    return Converter(level, classes, [_round(x) for x in icpt], weights)


def grouped_folds(pairs: Sequence[Pair], k: int, seed: int) -> list[int]:
    """読みでまとめた k 分割（同じ読みの対は同じ分割）。読みを並べてから seed で混ぜる。"""
    readings = sorted({p.reading for p in pairs})
    random.Random(seed).shuffle(readings)
    fold = {r: i % k for i, r in enumerate(readings)}
    return [fold[p.reading] for p in pairs]


def score_labels(pred: Sequence[str], gold: Sequence[str]) -> dict[str, float]:
    n = len(gold)
    full = sum(a == b for a, b in zip(pred, gold))
    reg = sum(a[:1] == b[:1] for a, b in zip(pred, gold))
    nuc = sum(a[1:] == b[1:] for a, b in zip(pred, gold))
    return {"n": n, "full": full / n, "register": reg / n, "nucleus": nuc / n}


def cross_validate(pairs: Sequence[Pair], info: InfoFn | None, level: Level, C: float,
                   pos_of: Callable[[Pair], str] | None = None, k: int = 5, seed: int = 0) -> dict[str, float]:
    folds = grouped_folds(pairs, k, seed)
    pred = [""] * len(pairs)
    for f in range(k):
        tr = [p for p, g in zip(pairs, folds) if g != f]
        conv = fit_converter(tr, info, level, C, pos_of, seed)
        for i, (p, g) in enumerate(zip(pairs, folds)):
            if g == f:
                pred[i] = conv.predict(p.page, p.reading, p.morae, p.tokyo_acc, pos_of(p) if pos_of else "",
                                       _info_of(info, level, p.page))
    return score_labels(pred, [p.label for p in pairs])


def cross_validate_rules(pairs: Sequence[Pair], k: int = 5, seed: int = 0) -> dict[str, float]:
    """比較用: B2 の多数決規則表を同じ分割で交差検証する。"""
    from .rules import fit_majority_rules

    folds = grouped_folds(pairs, k, seed)
    pred = [""] * len(pairs)
    for f in range(k):
        rules = fit_majority_rules([p for p, g in zip(pairs, folds) if g != f])
        for i, (p, g) in enumerate(zip(pairs, folds)):
            if g == f:
                t = tokyo_type(p.morae, p.tokyo_acc)
                pred[i] = DEFAULT_LABEL if t is None else rules.get((mora_bucket(p.morae), t), DEFAULT_LABEL)
    return score_labels(pred, [p.label for p in pairs])


@functools.lru_cache(maxsize=None)
def _tagger():
    import MeCab
    import unidic_lite

    return MeCab.Tagger(f"-d {unidic_lite.DICDIR}")


@functools.lru_cache(maxsize=1_000_000)
def mecab_info(surface: str) -> WordInfo:
    """表層だけを MeCab（unidic-lite）で解析する。B5 の語種の表（silver.build_goshu_table）と同じ辞書。"""
    nodes = []
    node = _tagger().parseToNode(surface)
    while node:
        if node.surface:
            nodes.append(node.feature.split(","))
        node = node.next
    if not nodes:
        return WordInfo(0, "none", "")
    if len(nodes) == 1:
        f = nodes[0]
        return WordInfo(1, f[12] if len(f) > 12 else "none", f[0])
    return WordInfo(len(nodes), "multi", "")


def mecab_nodes(text: str) -> list[tuple[str, str]]:
    """文（句）を MeCab（unidic-lite）で解析した (表層, 品詞の第 1 階層) の列。文脈の中の品詞が要るときに使う。"""
    out = []
    node = _tagger().parseToNode(text)
    while node:
        if node.surface:
            out.append((node.surface, node.feature.split(",")[0]))
        node = node.next
    return out


def _fields(line: str) -> dict[str, str]:
    return dict(c.split(":", 1) for c in line.split("\t") if ":" in c)


def rewrite_dictionary(dic_in: str | Path, dic_out: str | Path, conv: Converter, info: InfoFn = mecab_info) -> dict:
    """B3 の辞書の規則由来の行（keihan_src:rule）だけを変換器の値にして keihan_src:model にする。

    入力: UniDic の東京の核（pron の「_」の後。複数あれば最初）、品詞の第 1 階層、表層の MeCab の情報。
    それ以外の行（Wiktionary 由来・付与なし）はバイト単位でそのまま。"""
    from .lexicon import _parse_pron

    stats = {"total": 0, "model": 0, "changed": 0, "multi_tokyo": 0, "kept_rule": 0}
    old_tail = re.compile(r"\tkeihan_accent:([^\t]*)\tkeihan_src:rule$")
    with open(dic_in, "rb") as fin, open(dic_out, "wb") as fout:
        for raw in fin:
            stats["total"] += 1
            body = raw.rstrip(b"\r\n")
            eol = raw[len(body):]
            text = body.decode("utf-8")
            mt = old_tail.search(text)
            if not mt:
                fout.write(raw)
                continue
            d = _fields(text)
            reading, accs = _parse_pron(d.get("pron", ""))
            m = morae(reading)
            if not accs or m < 1:
                stats["kept_rule"] += 1
                fout.write(raw)
                continue
            stats["multi_tokyo"] += len(accs) > 1
            surface = d.get("surface", "")
            lab = conv.predict(surface, reading, m, accs[0], d.get("pos", "").split(",")[0], info(surface))
            stats["model"] += 1
            stats["changed"] += lab != mt.group(1)
            new = text[:mt.start()] + f"\tkeihan_accent:{lab}\tkeihan_src:model"
            fout.write(new.encode("utf-8") + eol)
    return stats


def wiktionary_pos(entries_tsv: str | Path) -> dict[tuple[str, str], str]:
    """keihan_entries.tsv の (ページ, 読み) -> UniDic の品詞の第 1 階層（対応が無ければ ""）。最初の項目を使う。"""
    from .lexicon import WIKT_POS_TO_UNIDIC

    out: dict[tuple[str, str], str] = {}
    with open(entries_tsv, encoding="utf-8") as f:
        next(f)
        for ln in f:
            c = ln.rstrip("\n").split("\t")
            pos = c[3] if len(c) > 3 else ""
            out.setdefault((c[0], c[1]), WIKT_POS_TO_UNIDIC.get(pos, ""))
    return out


def _fit_cmd(a) -> None:
    import importlib.metadata as md
    import os

    from .evaluate import read_split
    from .wiktionary import read_pairs_tsv

    wd = os.path.join(a.data_dir, "wiktionary")
    split = read_split(os.path.join(wd, "split.tsv"))
    train = [p for p in read_pairs_tsv(os.path.join(wd, "pairs.tsv")) if split.get(p.reading) == "train"]
    wpos = wiktionary_pos(os.path.join(wd, "keihan_entries.tsv"))

    def pos_of(p: Pair) -> str:
        return wpos.get((p.page, p.reading)) or mecab_info(p.page).upos or "?"

    grid = []
    rule_cv = cross_validate_rules(train, a.folds, a.seed)
    print(f"rule table: {rule_cv}", flush=True)
    for level in a.levels:
        for C in a.C:
            s = cross_validate(train, mecab_info, level, C, pos_of, a.folds, a.seed)
            grid.append({"level": level, "C": C, **s})
            print(f"level={level} C={C}: {s}", flush=True)
    best = min(grid, key=lambda g: (-round(g["full"], 6), g["level"], g["C"]))
    conv = fit_converter(train, mecab_info, best["level"], best["C"], pos_of, a.seed)
    vers = {p: md.version(p) for p in ("scikit-learn", "mecab-python3", "unidic-lite")}
    meta = {
        "trained_on": f"Wiktionary の京阪アクセント（data/keihan/wiktionary/pairs.tsv）の train 側 {len(train)} 対",
        "attribution": "Wiktionary 日本語版の記事（CC BY-SA 4.0）から抽出した京阪アクセントで学習した重み。"
                       "data/keihan/LICENSE-DATA.md を参照。",
        "level": best["level"], "C": best["C"], "seed": a.seed, "versions": vers,
    }
    conv.save(a.out, meta)
    metrics = {
        "selection": "train 側の読みでまとめた交差検証の full が最大のもの（同点は level、C の小さい方）。heldout は使わない",
        "folds": a.folds, "seed": a.seed, "n_train_pairs": len(train),
        "cv_rule_table": rule_cv, "cv_grid": grid,
        "chosen": {"level": best["level"], "C": best["C"]},
        "n_features": len(conv.weights), "classes": conv.classes, "versions": vers,
    }
    Path(a.metrics).write_text(json.dumps(metrics, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    print(json.dumps(metrics["chosen"]), "cv full", best["full"])


def update_metrics(path: str | Path, key: str, value) -> None:
    """metrics の JSON に key の項目を足す（同じ key は置き換え）。ほかの項目はそのまま残す。"""
    p = Path(path)
    d = json.loads(p.read_text(encoding="utf-8")) if p.exists() else {}
    d[key] = value
    p.write_text(json.dumps(d, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")


CPP_METRICS_KEY = "cpp_compatible"


def _fit_cpp_cmd(a) -> None:
    """C++ に移せる特徴（c1 / c2 / c3）だけで、train 側の交差検証で設定を選び、学習する（E2c）。"""
    import importlib.metadata as md
    import os

    from .evaluate import read_split
    from .wiktionary import read_pairs_tsv

    wd = os.path.join(a.data_dir, "wiktionary")
    split = read_split(os.path.join(wd, "split.tsv"))
    train = [p for p in read_pairs_tsv(os.path.join(wd, "pairs.tsv")) if split.get(p.reading) == "train"]
    grid = []
    for level in a.levels:
        for C in a.C:
            s = cross_validate(train, None, level, C, None, a.folds, a.seed)
            grid.append({"level": level, "C": C, **s})
            print(f"level={level} C={C}: {s}", flush=True)
    order = {lv: i for i, lv in enumerate(CPP_LEVELS)}
    best = min(grid, key=lambda g: (-round(g["full"], 6), order[g["level"]], g["C"]))
    conv = fit_converter(train, None, best["level"], best["C"], None, a.seed)
    vers = {"scikit-learn": md.version("scikit-learn")}
    meta = {
        "trained_on": f"Wiktionary の京阪アクセント（data/keihan/wiktionary/pairs.tsv）の train 側 {len(train)} 対",
        "attribution": "Wiktionary 日本語版の記事（CC BY-SA 4.0）から抽出した京阪アクセントで学習した重み。"
                       "data/keihan/LICENSE-DATA.md を参照。",
        "features": "C++ に移せる特徴だけ（表層・読み・拍数・東京の核）。品詞と MeCab の情報は使わない",
        "level": best["level"], "C": best["C"], "seed": a.seed, "versions": vers,
    }
    conv.save(a.out, meta)
    metrics = {
        "purpose": "C++ に移す変換器（mecari/keihan/tokyo_to_keihan_converter.cc）。特徴は 1 段目の出力から作れるものだけ",
        "selection": "train 側の読みでまとめた交差検証の full が最大のもの（同点は c1, c2, c3 の順、C の小さい方）。heldout は使わない",
        "pos": "使わない。公開モデル（1 段目）の出力には品詞が無いため、Wiktionary の品詞はすべて 1 つの区分（品詞なし）に写す",
        "folds": a.folds, "seed": a.seed, "n_train_pairs": len(train),
        "cv_grid": grid, "chosen": {"level": best["level"], "C": best["C"]}, "cv_chosen": {
            k: best[k] for k in ("n", "full", "register", "nucleus")},
        "n_features": len(conv.weights), "classes": conv.classes, "versions": vers,
        "weights": os.path.basename(a.out),
    }
    update_metrics(a.metrics, CPP_METRICS_KEY, metrics)
    print(json.dumps(metrics["chosen"]), "cv full", best["full"])


def _rewrite_cmd(a) -> None:
    stats = rewrite_dictionary(a.dic, a.out, Converter.load(a.converter))
    print(json.dumps(stats, ensure_ascii=False))


def main(argv: list[str] | None = None) -> None:
    import argparse

    from .evaluate import DEFAULT_DATA_DIR

    ap = argparse.ArgumentParser(description="東京式 -> 京阪式の変換器")
    sub = ap.add_subparsers(dest="cmd", required=True)
    f = sub.add_parser("fit", help="train 側で交差検証して設定を選び、学習して重みを保存する")
    f.add_argument("--data-dir", default=DEFAULT_DATA_DIR)
    f.add_argument("--out", required=True, help="重み（JSON）")
    f.add_argument("--metrics", required=True, help="交差検証の数字（JSON）")
    f.add_argument("--levels", type=int, nargs="+", default=list(LEVELS))
    f.add_argument("--C", type=float, nargs="+", default=[0.1, 0.3, 1.0, 3.0])
    f.add_argument("--folds", type=int, default=5)
    f.add_argument("--seed", type=int, default=20261216)
    f.set_defaults(fn=_fit_cmd)
    fc = sub.add_parser("fit-cpp", help="C++ に移せる特徴だけで交差検証して設定を選び、学習して重みを保存する（E2c）")
    fc.add_argument("--data-dir", default=DEFAULT_DATA_DIR)
    fc.add_argument("--out", required=True, help="重み（JSON）")
    fc.add_argument("--metrics", required=True, help="交差検証の数字を足す JSON（既存の項目は残す）")
    fc.add_argument("--levels", nargs="+", default=list(CPP_LEVELS), choices=list(CPP_LEVELS))
    fc.add_argument("--C", type=float, nargs="+", default=[0.1, 0.3, 1.0, 3.0])
    fc.add_argument("--folds", type=int, default=5)
    fc.add_argument("--seed", type=int, default=20261216)
    fc.set_defaults(fn=_fit_cpp_cmd)
    r = sub.add_parser("rewrite-dic", help="B3 の辞書の keihan_src:rule の行を変換器の値にする")
    r.add_argument("--dic", required=True)
    r.add_argument("--converter", required=True)
    r.add_argument("--out", required=True)
    r.set_defaults(fn=_rewrite_cmd)
    a = ap.parse_args(argv)
    a.fn(a)


if __name__ == "__main__":
    main()
