# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
import json

import pytest

from keihan_tools.converter import (
    Converter,
    WordInfo,
    features,
    fit_converter,
    grouped_folds,
    rewrite_dictionary,
    valid_label,
)
from keihan_tools.wiktionary import Pair

INFO = WordInfo(nnodes=1, goshu="和", upos="名詞")


def test_features_rule_level_is_bucket_and_type_only():
    assert features("雨", "あめ", 2, 1, "名詞", INFO, level=0) == {"bt": "2|atamadaka"}


def test_features_full_level_has_shape_mecab_and_combinations():
    f = features("東京", "とーきょー", 4, 0, "名詞", WordInfo(1, "固", "名詞"), level=3)
    assert f["bt"] == "4+|heiban"
    assert f["m"] == "4" and f["acc"] == "0" and f["fromend"] == "-1"
    assert f["first"] == "と" and f["last"] == "ー"
    assert f["scr"] == "K" and f["pos"] == "名詞"
    assert f["goshu"] == "固" and f["nnodes"] == "1"
    assert f["k0"] == "東" and f["kl"] == "京"
    assert f["goshu_bt"] == "固|4+|heiban" and f["pos_bt"] == "名詞|4+|heiban"


def test_features_multi_node_has_no_single_goshu():
    f = features("東京大学", "とーきょーだいがく", 8, 5, "名詞", WordInfo(2, "multi", ""), level=3)
    assert f["goshu"] == "multi" and f["nnodes"] == "2" and f["m"] == "6"


def test_valid_label():
    assert valid_label("H0", 1) and valid_label("L2", 2) and valid_label("H3", 3)
    assert not valid_label("L1", 3)  # 上野式に L1 は無い
    assert not valid_label("H4", 3)  # 核が拍数を超える


def _toy_converter():
    return Converter(level=0, classes=["H0", "H1", "L1", "L3"], intercept=[0.0, 0.0, 0.0, 0.0],
                     weights={"bt=2|heiban": [1.0, 0.0, 5.0, 0.0], "bt=2|atamadaka": [0.0, 2.0, 0.0, 0.0]})


def test_predict_skips_invalid_labels():
    c = _toy_converter()
    assert c.predict("あめ", "あめ", 2, 0, "", INFO) == "H0"  # L1 が最高点でも出さない
    assert c.predict("あめ", "あめ", 2, 1, "", INFO) == "H1"


def test_json_round_trip(tmp_path):
    c = _toy_converter()
    p = tmp_path / "c.json"
    c.save(p, meta={"seed": 1})
    d = json.loads(p.read_text(encoding="utf-8"))
    assert d["meta"] == {"seed": 1}
    c2 = Converter.load(p)
    assert c2.predict("あめ", "あめ", 2, 1, "", INFO) == "H1"
    assert c2.classes == c.classes and c2.level == 0


def test_grouped_folds_keep_readings_together_and_are_seeded():
    pairs = [Pair(r, 2, 0, "H0", r) for r in ["あ", "い", "う", "え", "お", "か", "き"]] + [Pair("あ", 2, 0, "H0", "亜")]
    f1 = grouped_folds(pairs, 3, seed=7)
    f2 = grouped_folds(pairs, 3, seed=7)
    assert f1 == f2
    assert f1[0] == f1[-1]  # 同じ読みは同じ分割
    assert set(f1) == {0, 1, 2}


def test_fit_learns_a_simple_mapping():
    pytest.importorskip("sklearn")
    pairs = []
    for i in range(30):
        pairs.append(Pair(f"よみ{i}a", 2, 0, "H0", f"語{i}a"))
        pairs.append(Pair(f"よみ{i}b", 2, 1, "L2", f"語{i}b"))
    info = lambda s: INFO  # noqa: E731
    c = fit_converter(pairs, info, level=1, C=1.0)
    assert c.predict("新", "あら", 2, 0, "名詞", INFO) == "H0"
    assert c.predict("新", "あら", 2, 1, "名詞", INFO) == "L2"


def test_rewrite_dictionary_replaces_only_rule_rows(tmp_path):
    src = tmp_path / "in.ltsv"
    rows = [
        "surface:雨\tpron:あめ_1\tpos:名詞,普通名詞,一般,*,*,*\tcost:1\tkeihan_accent:H1\tkeihan_src:rule",
        "surface:桜\tpron:さくら_0\tpos:名詞,普通名詞,一般,*,*,*\tcost:1\tkeihan_accent:H0",
        "surface:の\tpron:の\tpos:助詞,格助詞,*,*,*,*\tcost:1",
        "surface:飴\tpron:あめ_0,1\tpos:名詞,普通名詞,一般,*,*,*\tcost:1\tkeihan_accent:H0\tkeihan_src:rule",
    ]
    src.write_bytes(("\n".join(rows) + "\n").encode("utf-8"))
    out = tmp_path / "out.ltsv"
    c = _toy_converter()
    stats = rewrite_dictionary(src, out, c, info=lambda s: INFO)
    got = out.read_text(encoding="utf-8").split("\n")
    assert got[0] == rows[0].replace("keihan_accent:H1\tkeihan_src:rule", "keihan_accent:H1\tkeihan_src:model")
    assert got[1] == rows[1] and got[2] == rows[2]
    # 東京の核が複数のときは最初の核（UniDic の第 1 候補）で引く: あめ_0 -> H0
    assert got[3].endswith("keihan_accent:H0\tkeihan_src:model")
    assert stats["model"] == 2 and stats["changed"] == 0 and stats["multi_tokyo"] == 1


# --- E2c: C++ に移せる特徴（MeCab も品詞も使わない） ---
from keihan_tools.converter import CPP_LEVELS  # noqa: E402


def test_cpp_levels_use_only_surface_reading_morae_and_nucleus():
    f1 = features("東京", "とーきょー", 4, 0, "名詞", WordInfo(1, "固", "名詞"), level="c1")
    assert f1 == {"bt": "4+|heiban", "m": "4", "acc": "0", "mt": "4|heiban", "fromend": "-1", "first": "と",
                  "last": "ー", "sp2": "True", "spnuc": "na", "scr": "K"}
    # 品詞や MeCab の情報を変えても特徴は同じ
    assert features("東京", "とーきょー", 4, 0, "動詞", WordInfo(2, "multi", ""), level="c1") == f1
    f2 = features("東京", "とーきょー", 4, 0, "", INFO, level="c2")
    assert {k: f2[k] for k in ("k0", "kl", "k0_bt", "first_bt")} == {
        "k0": "東", "kl": "京", "k0_bt": "東|4+|heiban", "first_bt": "と|4+|heiban"}
    assert "pos" not in f2 and "goshu" not in f2 and "pos_bt" not in f2 and "goshu_bt" not in f2
    f3 = features("食べる", "たべる", 3, 2, "", INFO, level="c3")
    assert f3["send"] == "る" and f3["send_bt"] == "る|3|nakadaka"
    assert features("東京", "とーきょー", 4, 0, "", INFO, level="c3")["send"] == "K"
    assert CPP_LEVELS == ("c1", "c2", "c3")


def test_cpp_level_converter_predicts_without_pos_and_info():
    c = Converter(level="c1", classes=["H0", "L2"], intercept=[0.0, 0.0], weights={"acc=1": [0.0, 1.0]})
    assert c.predict("雨", "あめ", 2, 1, "", None) == "L2"
    assert c.predict("雨", "あめ", 2, 0, "", None) == "H0"


def test_fit_cpp_level_round_trips_level_name(tmp_path):
    pytest.importorskip("sklearn")
    pairs = [Pair(f"よみ{i}", 2, i % 2, "H0" if i % 2 == 0 else "L2", f"語{i}") for i in range(40)]
    c = fit_converter(pairs, None, level="c1", C=1.0)
    p = tmp_path / "c.json"
    c.save(p)
    c2 = Converter.load(p)
    assert c2.level == "c1"
    assert c2.predict("新", "あら", 2, 1, "", None) == "L2"


def test_update_metrics_keeps_existing_entries(tmp_path):
    from keihan_tools.converter import update_metrics

    p = tmp_path / "m.json"
    p.write_text(json.dumps({"chosen": {"level": 3, "C": 0.3}, "cv_grid": [1]}, ensure_ascii=False), encoding="utf-8")
    update_metrics(p, "cpp_compatible", {"chosen": {"level": "c2", "C": 0.3}})
    d = json.loads(p.read_text(encoding="utf-8"))
    assert d["chosen"] == {"level": 3, "C": 0.3} and d["cv_grid"] == [1]
    assert d["cpp_compatible"] == {"chosen": {"level": "c2", "C": 0.3}}
