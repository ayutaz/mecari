# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""docs/keihan/MODEL_CARD.md の数字が、コミットした記録と合うことを確かめる。

記録: 学習データの manifest、converter_metrics.json、heldout_word_metrics.json、Wiktionary の TSV、
data/keihan/gen の gate.json と mass_manifest.json、lexicon-stats.md、機能語のリストと表。
カードは手で書くので、記録と食い違ったまま公開しないための検査。期待値は記録から計算する
（数字の文字列を直に書かない）。数字は小数 3 桁、件数は 3 桁ごとのカンマで書く。
"""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
CARD = ROOT / "docs" / "keihan" / "MODEL_CARD.md"
DATA = ROOT / "data" / "keihan"
GEN = DATA / "gen"


def _card() -> str:
    return CARD.read_text(encoding="utf-8")


def _json(p: Path) -> dict:
    return json.loads(p.read_text(encoding="utf-8"))


def _f3(x: float) -> str:
    return f"{x:.3f}"


def _row(text: str, label: str, *cells: str) -> bool:
    """表のどれか 1 行で、label を含むセルの後ろに cells がこの順で（間を飛ばしてよい）並ぶ。"""
    for ln in text.splitlines():
        if not ln.startswith("|"):
            continue
        row = [c.strip().replace("**", "") for c in ln.strip().strip("|").split("|")]
        for i, c in enumerate(row):
            if label in c:
                rest = iter(row[i + 1:])
                if all(any(x == want for x in rest) for want in cells):
                    return True
                break
    return False


def _tsv_rows(p: Path) -> list[list[str]]:
    """先頭の見出しの行と # の行を除いた TSV の行。"""
    lines = [ln for ln in p.read_text(encoding="utf-8").splitlines() if ln and not ln.startswith("#")]
    return [ln.split("\t") for ln in lines[1:]]


def _section(card: str, heading: str) -> str:
    i = card.index(heading)
    j = card.find("\n## ", i + len(heading))
    return card[i:] if j < 0 else card[i:j]


def _n_eval_sentences() -> int:
    return len((DATA / "eval" / "claude_eval_sentences.jsonl").read_text(encoding="utf-8").splitlines())


def test_training_data_counts_match_the_two_stage_manifest():
    card = _card()
    man = _json(DATA / "train" / "e2b_fix1_manifest.json")
    labels = {"wikipedia": "Wikipedia", "codex": "Codex", "cpjd": "CPJD"}
    for src, n in man["counts"].items():
        tr, dev = man["splits"]["train"][src], man["splits"]["dev"][src]
        assert _row(card, labels[src], f"{n:,}", f"{tr:,}", f"{dev:,}"), src
    total_tr = sum(man["splits"]["train"].values())
    total_dev = sum(man["splits"]["dev"].values())
    assert _row(card, "合計", f"{man['total']:,}", f"{total_tr:,}", f"{total_dev:,}")
    claude = str(man["claude_records"])
    assert _row(card, "Claude が書いた文", claude, claude, claude)
    for name, sha in man["files"].items():
        assert sha["sha256"] in card, name
    c = man["counts"]
    assert f"{c['codex']:,} / {c['codex'] + c['cpjd']:,}" in card


def test_converter_cross_validation_matches_converter_metrics():
    card = _card()
    m = _json(DATA / "rules" / "converter_metrics.json")
    cpp = m["cpp_compatible"]
    assert f"{cpp['n_train_pairs']:,}" in card
    ch = cpp["chosen"]
    assert _row(card, f"{ch['level']}、C={ch['C']}", _f3(cpp["cv_chosen"]["full"]),
                _f3(cpp["cv_chosen"]["register"]), _f3(cpp["cv_chosen"]["nucleus"]))
    r = m["cv_rule_table"]
    assert _row(card, "規則表（B2", _f3(r["full"]), _f3(r["register"]), _f3(r["nucleus"]))
    pch = m["chosen"]
    py = next(g for g in m["cv_grid"] if g["level"] == pch["level"] and g["C"] == pch["C"])
    assert _row(card, f"Python の変換器 level {pch['level']}、C={pch['C']}", _f3(py["full"]),
                _f3(py["register"]), _f3(py["nucleus"]))
    top = max(int(c[1:]) for c in cpp["classes"] if c[0] == "H")
    assert f"H{top} まで" in card and f"{top + 1} 拍目以降" in card


def test_heldout_numbers_match_the_recorded_metrics():
    card = _card()
    hm = _json(DATA / "eval" / "heldout_word_metrics.json")
    assert f"n={hm['heldout']['n']}" in card
    for key, s in hm["systems"].items():
        assert _row(card, s["label"], _f3(s["full"]), _f3(s["register"]), _f3(s["nucleus"])), key
    model = hm["two_stage_model"]
    assert model["file"] in card and model["sha256"] in card
    assert f"{model['bytes']:,} バイト" in card
    sy = hm["systems"]
    conv, ts, b0, b0c = (sy[k]["full"] for k in ("converter", "two_stage", "B0", "B0_converter"))
    assert f"B0 より {_f3(conv - b0)} 高く" in card
    assert f"B0′ より {_f3(b0c - conv)} 低い" in card
    n = hm["heldout"]["n"]
    assert f"{n} 語のうち {round((b0c - conv) * n)} 語" in card
    assert f"converter より {_f3(conv - ts)} 低い" in card
    assert f"教師′ {_f3(sy['teacher_converter']['full'])} に対しモデル {_f3(ts)}" in card


def test_structure_checks_compare_every_column_with_the_metrics():
    card = _card()
    hm = _json(DATA / "eval" / "heldout_word_metrics.json")
    keys = ("n_phrases", "n_low_phrases", "n_l1", "n_register_inconsistent", "n_pitch_mismatch", "n_fallback")
    for mode, s in hm["structure_eval_sentences"].items():
        assert s["n_sentences"] == _n_eval_sentences()
        assert _row(card, mode, *(str(s[k]) for k in keys)), mode
    assert f"評価文 {_n_eval_sentences()} 件" in card


def test_codex_breakdown_screening_and_marker_rate_match_mass_manifest():
    card = _card()
    mm = _json(GEN / "mass_manifest.json")
    st = mm["stats"]
    wiki, repo = st["kept_by_place"]["work_only"], st["kept_by_place"]["repo"]
    convert, free = st["kept_by_task"]["convert"], st["kept_by_task"]["free"]
    assert st["kept"] == _json(DATA / "train" / "e2b_fix1_manifest.json")["counts"]["codex"]
    assert f"Wikipedia の文の大阪弁への書き換え {wiki:,}" in card
    assert f"（common_set1）の書き換え {convert - wiki:,}" in card
    assert f"自由作文 {free:,}" in card
    assert f"{repo:,} 文" in card and f"{wiki:,} 文" in card
    labels = {"copy": "写し", "ascii": "英字", "meta": "説明文の混入", "banned": "禁止語",
              "eval_match": "評価文との一致", "eval_overlap": "評価文との 10 字以上の部分一致",
              "duplicate": "重複"}
    rej = st["rejected_by_generator"]["codex"]
    assert set(rej) == set(labels)
    for k, n in rej.items():
        assert f"{labels[k]} {n:,}" in card, k
    marker = st["with_marker"]
    assert f"{marker:,} / {st['kept']:,}" in card
    assert f"{round(100 * marker / st['kept'])}%" in card
    assert f"{round(100 * wiki / convert)}%" in card
    g = mm["generators"]["codex"]
    assert f"Codex CLI {g['cli_version'].split()[-1]}" in card
    assert f"モデル {g['model']}" in card and f"推論 {g['reasoning_effort']}" in card
    v, d = g["cli_version"].split()[-1], mm["created_at"][:10]
    assert f"Codex CLI {v}、{g['model']}、推論 {g['reasoning_effort']}、{d}" in card


def test_gate_numbers_match_gate_json():
    card = _card()
    gate = _json(GEN / "gate.json")
    names = {"codex": "Codex", "gpt-oss-120b": "gpt-oss-120b", "qwen3-swallow-32b": "Qwen3-Swallow",
             "gemma-4": "Gemma 4"}
    for k, g in gate["generators"].items():
        assert f"{names[k]} {round(100 * g['marker_rate'])}%" in card, k
        assert (g["status"] == "pass") == (k in gate["passing"])
    t = gate["thresholds"]
    assert f"写し率 {round(100 * t['max_copy_rate'])}% 以下" in card
    assert f"{round(100 * t['min_marker_rate'])}% 以上" in card
    assert f"行数の食い違い {t['max_mismatches']}" in card
    n_all = {g["n_all"] for g in gate["generators"].values()}
    assert len(n_all) == 1
    assert f"各 {n_all.pop()} 文" in card
    passing = "、".join(names[k] for k in gate["passing"])
    assert f"合格は {passing} だけ" in card


def test_wiktionary_counts_are_recounted_from_the_tsvs():
    card = _card()
    wk = DATA / "wiktionary"
    entries = _tsv_rows(wk / "keihan_entries.tsv")
    pairs = _tsv_rows(wk / "pairs.tsv")
    split = {r[0]: r[1] for r in _tsv_rows(wk / "split.tsv")}
    tr = sum(1 for p in pairs if split[p[1]] == "train")
    ho = sum(1 for p in pairs if split[p[1]] == "heldout")
    assert tr + ho == len(pairs)
    assert f"{len(entries):,} 項目" in card and f"{len(pairs):,} 対" in card
    assert f"train {tr:,} 対" in card and f"held-out {ho:,} 対" in card
    assert tr == _json(DATA / "rules" / "converter_metrics.json")["cpp_compatible"]["n_train_pairs"]
    assert ho == _json(DATA / "eval" / "heldout_word_metrics.json")["heldout"]["n"]


def test_dictionary_and_function_word_counts_match_their_sources():
    card = _card()
    stats = (ROOT / "docs" / "keihan" / "lexicon-stats.md").read_text(encoding="utf-8")

    def cell(label: str) -> str:
        for ln in stats.splitlines():
            if not ln.startswith("|"):
                continue
            row = [c.strip() for c in ln.strip().strip("|").split("|")]
            if row[0].startswith(label):
                return row[1]
        raise AssertionError(label)

    for label in ("総行数", "Wiktionary 由来", "規則由来"):
        assert f"{cell(label)} 行" in card, label
    words = [ln for ln in (DATA / "rules" / "function_words.txt").read_text(encoding="utf-8").splitlines()
             if ln and not ln.startswith("#")]
    assert f"{len(words):,} 語" in card
    surfaces = _tsv_rows(DATA / "rules" / "function_surfaces.tsv")
    assert f"{len(surfaces)} 件の上書き" in card
    versions = _json(DATA / "rules" / "converter_metrics.json")["versions"]
    assert f"unidic-lite {versions['unidic-lite']}" in card


def test_two_stage_training_numbers_match_records():
    card = _card()
    t = _json(DATA / "eval" / "heldout_word_metrics.json")["two_stage_model"]["training"]
    man = _json(DATA / "train" / "e2b_fix1_manifest.json")
    assert t["train_sentences"] == sum(man["splits"]["train"].values())
    assert t["dev_sentences"] == sum(man["splits"]["dev"].values())
    assert f"エポック {t['best_accent_epoch']}（{_f3(t['dev_accent_accuracy'])}）" in card
    assert f"r={man['config']['r']} c={man['config']['c']}" in card
    assert f"train {t['train_sentences']:,} 文（dev {t['dev_sentences']:,} 文）" in card


def test_english_summary_numbers_match_records():
    en = _section(_card(), "## English summary")
    hm = _json(DATA / "eval" / "heldout_word_metrics.json")
    sy = hm["systems"]
    assert f"n={hm['heldout']['n']}" in en
    assert f"converter {_f3(sy['converter']['full'])}" in en
    assert f"two_stage {_f3(sy['two_stage']['full'])}" in en
    assert f"B0 (public model + rule table) {_f3(sy['B0']['full'])}" in en
    assert f"B0′ (Python converter with POS) {_f3(sy['B0_converter']['full'])}" in en
    st = hm["structure_eval_sentences"]
    assert f"{max(s['n_l1'] for s in st.values())} L1" in en
    assert f"{max(s['n_register_inconsistent'] for s in st.values())} register inconsistencies" in en
    assert f"{_n_eval_sentences()} evaluation-only sentences" in en
    man = _json(DATA / "train" / "e2b_fix1_manifest.json")
    c = man["counts"]
    assert f"Wikipedia {c['wikipedia']:,}" in en and f"Osaka sentences {c['codex']:,}" in en
    assert f"CPJD Osaka speaker {c['cpjd']:,}" in en
    assert f"`claude_records` {man['claude_records']}" in en
    n_train = _json(DATA / "rules" / "converter_metrics.json")["cpp_compatible"]["n_train_pairs"]
    assert f"{n_train:,} train pairs" in en
    st_m = _json(GEN / "mass_manifest.json")["stats"]
    assert f"{st_m['with_marker']:,} / {st_m['kept']:,}" in en


def test_card_states_what_was_not_used_and_not_verified():
    card = _card()
    for needle in ("JMD", "gpt-oss-120b", "Qwen3-Swallow", "Gemma", "gate.json", "人による確認",
                   "CC BY-SA 4.0", "BSD-3-Clause", "Apache License 2.0", "ayutaz/mecari",
                   "L18-1067", "https://sites.google.com/site/shinnosuketakamichi/research-topics/cpjd_corpus"):
        assert needle in card, needle


def test_reproduction_steps_use_only_in_tree_tools():
    """§9 の手順は、このブランチの道具だけで書く（別ブランチを指さない）。名前を挙げたモジュールは import できる。"""
    import importlib
    import re

    steps = _section(_card(), "## 9.")
    assert "feat/keihan-gen" not in steps and "KEIHAN_VAST_SRC" not in steps
    mods = sorted(set(re.findall(r"python -m (keihan_tools(?:\.\w+)+)", steps)))
    assert {"keihan_tools.function_words", "keihan_tools.gen.run_mass", "keihan_tools.e2_data"} <= set(mods)
    for m in mods:
        importlib.import_module(m)
    for path in re.findall(r"`((?:tools|data|mecari)/[\w./-]+)`", steps):
        assert (ROOT / path.rstrip("/")).exists(), path
    # リポジトリの外のデータは、何が要るかを書く
    for needle in ("Wikipedia", "CPJD", "codex_wiki", "dic.ltsv", "jawiktionary"):
        assert needle in steps, needle
