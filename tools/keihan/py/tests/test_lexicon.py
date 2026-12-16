# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
from pathlib import Path

from keihan_tools.lexicon import annotate_dictionary
from keihan_tools.rules import read_rules_tsv
from keihan_tools.wiktionary import KeihanEntry, split_entries

RULES = {
    ("2", "heiban"): "H0", ("2", "atamadaka"): "H1", ("2", "odaka"): "H1", ("2", "nakadaka"): "H1",
    ("3", "heiban"): "L0", ("3", "atamadaka"): "H1", ("3", "nakadaka"): "H0", ("3", "odaka"): "L2",
    ("1", "heiban"): "H0", ("1", "atamadaka"): "H0", ("1", "nakadaka"): "H0", ("1", "odaka"): "H0",
    ("4+", "heiban"): "H0", ("4+", "atamadaka"): "H1", ("4+", "nakadaka"): "H0", ("4+", "odaka"): "H0",
}
TAIL = "\tcost:1\tlid:1\trid:1\tsummary:1,1"
NOUN = "名詞,普通名詞,一般,*,*,*"


def line(surface, pron, pos):
    return f"surface:{surface}\tpron:{pron}\tpos:{pos}{TAIL}"


def run(tmp_path: Path, lines, entries, **kw):
    src = tmp_path / "dic.ltsv"
    src.write_bytes(("\n".join(lines) + "\n").encode("utf-8"))
    out = tmp_path / "out.ltsv"
    stats = annotate_dictionary(src, entries, RULES, out, **kw)
    return stats, out.read_bytes().decode("utf-8").split("\n")[:-1]


def test_reading_and_pos_match_gets_wiktionary_label(tmp_path):
    ents = [KeihanEntry("はし", "L2", "名詞", "橋")]
    l = line("橋", "はし_2", NOUN)
    stats, out = run(tmp_path, [l], ents, split={"はし": "train"})
    assert out[0] == l + "\tkeihan_accent:L2"
    assert stats.wiktionary == 1 and stats.rule == 0


def test_homophone_decided_by_pos(tmp_path):
    ents = [KeihanEntry("いろ", "H1", "名詞", "色"), KeihanEntry("いろ", "L0", "動詞", "いろ")]
    lines = [line("色", "いろ_2", NOUN), line("いろ", "いろ_0", "動詞,一般,*,*,五段-ラ行,終止形-一般")]
    stats, out = run(tmp_path, lines, ents, split={"いろ": "train"})
    assert out[0].endswith("\tkeihan_accent:H1") and "keihan_src" not in out[0]
    assert out[1].endswith("\tkeihan_accent:L0") and "keihan_src" not in out[1]


def test_undecidable_homophone_gets_no_wiktionary_value(tmp_path):
    # 同じページ・同じ品詞でラベルが割れる -> 決められない。規則（2 拍・頭高 -> H1）だけ付く
    ents = [KeihanEntry("かみ", "H1", "名詞", "神"), KeihanEntry("かみ", "L0", "名詞", "神")]
    stats, out = run(tmp_path, [line("神", "かみ_1", NOUN)], ents, split={"かみ": "train"})
    assert out[0].endswith("\tkeihan_accent:H1\tkeihan_src:rule")
    assert stats.undecided == 1 and stats.wiktionary == 0 and stats.rule == 1


def test_surface_breaks_tie_among_same_pos(tmp_path):
    ents = [KeihanEntry("かみ", "H1", "名詞", "紙"), KeihanEntry("かみ", "L0", "名詞", "髪")]
    stats, out = run(tmp_path, [line("髪", "かみ_2", NOUN)], ents, split={"かみ": "train"})
    assert out[0].endswith("\tkeihan_accent:L0") and "keihan_src" not in out[0]


def test_other_pos_entries_do_not_apply(tmp_path):
    ents = [KeihanEntry("あか", "L0", "形容詞", "赤")]
    stats, out = run(tmp_path, [line("赤", "あか_1", NOUN)], ents, split={"あか": "train"})
    assert stats.wiktionary == 0 and out[0].endswith("keihan_src:rule")


def test_heldout_reading_never_gets_wiktionary_value(tmp_path):
    ents = [KeihanEntry("はし", "L2", "名詞", "橋")]
    l = line("橋", "はし_2", NOUN)
    stats, out = run(tmp_path, [l], ents, split={"はし": "heldout"})
    assert out[0] == l + "\tkeihan_accent:H1\tkeihan_src:rule"  # 2 拍・尾高 -> 規則 H1
    assert stats.wiktionary == 0 and stats.rule == 1 and stats.heldout_rule_only == 1
    stats2, out2 = run(tmp_path, [l], ents, split={"はし": "heldout"}, exclude_heldout=False)
    assert out2[0].endswith("\tkeihan_accent:L2") and stats2.wiktionary == 1


def test_default_split_is_split_entries(tmp_path):
    ents = [KeihanEntry(f"あ{c}{d}", "H0", "名詞", f"あ{c}{d}") for c in "いうえお" for d in "かさたなはまやらわ"]
    sp = split_entries(ents)
    held = [e.reading for e in ents if sp[e.reading] == "heldout"][:3]
    train = [e.reading for e in ents if sp[e.reading] == "train"][:3]
    assert held and train
    lines = [line(r, r + "_1", NOUN) for r in held + train]
    stats, out = run(tmp_path, lines, ents)
    assert all("keihan_src:rule" in o for o in out[:3])
    assert all("keihan_src" not in o and "keihan_accent:H0" in o for o in out[3:])


def test_unannotated_lines_byte_identical_and_l1_never(tmp_path):
    lines = [line("あ", "あ", "助詞,格助詞,*,*,*,*"),            # アクセント無し・対象外
             line("亜", "あ_1", "接頭辞,*,*,*,*,*"),               # 接頭辞は規則の対象外
             line("食べれ", "たべれ_3", "動詞,一般,*,*,下一段-バ行,仮定形-一般"),  # 活用形は対象外
             line("橋", "はし_2", NOUN)]
    ents = [KeihanEntry("はし", "L1", "名詞", "橋")]  # L1 は決して出さない
    stats, out = run(tmp_path, lines, ents, split={"はし": "train"})
    assert out[:3] == lines[:3]
    assert "L1" not in "".join(out)
    assert out[3].endswith("keihan_src:rule")


def test_multiple_tokyo_accents_need_agreement(tmp_path):
    lines = [line("x", "あいう_0,1", NOUN),   # 平板 L0 と 頭高 H1 は不一致
             line("y", "あいう_0,0", NOUN)]
    stats, out = run(tmp_path, lines, [], split={})
    assert out[0] == lines[0]
    assert out[1].endswith("keihan_accent:L0\tkeihan_src:rule")
    assert stats.tokyo_ambiguous == 1


def test_same_reading_different_surface_gets_rule_only(tmp_path):
    ents = [KeihanEntry("はし", "L2", "名詞", "橋")]
    stats, out = run(tmp_path, [line("端", "はし_2", NOUN)], ents, split={"はし": "train"})
    assert out[0].endswith("\tkeihan_accent:H1\tkeihan_src:rule")
    assert stats.wiktionary == 0 and stats.rule == 1


def test_proper_noun_gets_rule_only_even_if_surface_matches(tmp_path):
    ents = [KeihanEntry("かれー", "L0", "名詞", "カレー")]
    l = line("カレー", "かれー_1", "名詞,固有名詞,地名,一般,*,*")
    stats, out = run(tmp_path, [l], ents, split={"かれー": "train"})
    assert out[0] == l + "\tkeihan_accent:H1\tkeihan_src:rule"
    assert stats.wiktionary == 0


def test_surface_normalisation_kana_and_width(tmp_path):
    ents = [KeihanEntry("あめ", "L2", "名詞", "アメ"), KeihanEntry("ばなな", "H0", "名詞", "ばなな")]
    lines = [line("あめ", "あめ_1", NOUN), line("ﾊﾞﾅﾅ", "ばなな_0", NOUN)]
    stats, out = run(tmp_path, lines, ents, split={"あめ": "train", "ばなな": "train"})
    assert out[0].endswith("keihan_accent:L2") and "keihan_src" not in out[0]
    assert out[1].endswith("keihan_accent:H0") and "keihan_src" not in out[1]


def test_rules_tsv_loader():
    r = read_rules_tsv(str(Path(__file__).resolve().parents[4] / "data/keihan/rules/tokyo_to_keihan.tsv"))
    assert len(r) == 16 and all(v != "L1" for v in r.values())
