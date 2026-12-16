# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
import pytest

from keihan_tools.silver import label_sentence, load_lexicon

RULES = {
    ("2", "heiban"): "H0", ("2", "atamadaka"): "H1", ("2", "odaka"): "H1", ("2", "nakadaka"): "H1",
    ("3", "heiban"): "L0", ("3", "atamadaka"): "H1", ("3", "nakadaka"): "H0", ("3", "odaka"): "L2",
    ("1", "heiban"): "H0", ("1", "atamadaka"): "H0", ("1", "nakadaka"): "H0", ("1", "odaka"): "H0",
    ("4+", "heiban"): "H0", ("4+", "atamadaka"): "H1", ("4+", "nakadaka"): "H0", ("4+", "odaka"): "H0",
}


def test_dictionary_label_for_phrase_head_used_first():
    lex = {("桜", "さくら"): "H2"}
    assert label_sentence("桜(^さくら)", lex, RULES) == "桜(^さく!ら)"


def test_rules_used_when_not_in_dictionary():
    assert label_sentence("桜(^さくら)", {}, RULES) == "桜(^Lさくら)"  # 3 拍平板 -> L0


def test_dictionary_head_label_covers_whole_phrase_with_particle():
    lex = {("桜", "さくら"): "H2"}
    assert label_sentence("桜(^さくら)が(が)", lex, RULES) == "桜(^さく!ら)が(が)"


def test_register_preserved_from_front_part_of_compound():
    # 犬が: 句全体（3 拍平板）は L0 だが、前部の犬（2 拍平板）の式は H
    assert label_sentence("犬(^いぬ)が(が)", {}, RULES) == "犬(^いぬ)が(が)"


SINO = {"電話": "漢"}


def test_two_kanji_sino_japanese_is_exception():
    # 電話 = でんわ（語種 漢）。前部の式を保存せず 1 語として扱う（3 拍平板 L0）
    assert label_sentence("電(^でん)話(わ)", {}, RULES, goshu=SINO) == "電(^Lでん)話(わ)"


def test_kun_reading_two_kanji_keeps_register_preservation():
    # 手紙 = てがみ（語種 和）。複合語として前部（手 = 1 拍平板 H）の式を保存
    assert label_sentence("手(^て)紙(がみ)", {}, RULES, goshu={"手紙": "和"}) == "手(^て)紙(がみ)"
    assert label_sentence("山(^やま)道(みち)", {}, RULES, goshu={"山道": "和"}) == "山(^やま)道(みち)"


def test_unknown_goshu_keeps_register_preservation():
    assert label_sentence("電(^でん)話(わ)", {}, RULES) == "電(^でん)話(わ)"
    assert label_sentence("電(^でん)話(わ)", {}, RULES, goshu={}) == "電(^でん)話(わ)"
    assert label_sentence("電(^でん)話(わ)", {}, RULES, goshu={"電話": "混"}) == "電(^でん)話(わ)"


def test_particle_phrase_keeps_front_register():
    assert label_sentence("手(^て)を(が)", {}, RULES, goshu=SINO) == "手(^て)を(が)"


def test_sino_japanese_two_kanji_dictionary_lookup_on_whole_word():
    lex = {("電話", "でんわ"): "H2"}
    assert label_sentence("電(^でん)話(わ)", lex, RULES, goshu=SINO) == "電(^でん!)話(わ)"


def test_multiple_phrases_and_tail_kept():
    out = label_sentence("桜(^さくら)が(が)咲く(^Lさく)。{sil-m}", {}, RULES)
    assert out.endswith("。{sil-m}")
    assert out.count("^") == 2


def test_nucleus_from_tokyo_input_maps_through_rules():
    # 東京の尾高（さくら!）-> 3 拍尾高 L2
    assert label_sentence("桜(^さくら!)", {}, RULES) == "桜(^Lさく!ら)"


def test_heldout_readings_excluded_from_lexicon(tmp_path):
    p = tmp_path / "d.ltsv"
    p.write_text(
        "surface:橋\tpron:はし_2\tpos:名詞,普通名詞,一般,*,*,*\tkeihan_accent:L0\n"          # Wiktionary 由来
        "surface:箸\tpron:はし_1\tpos:名詞,普通名詞,一般,*,*,*\tkeihan_accent:H2\n"          # heldout の読み
        "surface:雲\tpron:くも_1\tpos:名詞,普通名詞,一般,*,*,*\tkeihan_accent:H1\tkeihan_src:rule\n"  # 規則由来
        "surface:犬\tpron:いぬ_0\tpos:名詞,普通名詞,一般,*,*,*\n",
        encoding="utf-8")
    lex = load_lexicon(p, heldout_readings={"はし"})
    assert lex == {}
    lex = load_lexicon(p, heldout_readings={"くも"})
    assert lex == {("橋", "はし"): "L0", ("箸", "はし"): "H2"}
    assert ("雲", "くも") not in lex  # 規則由来は辞書の値として使わない


def test_heldout_word_not_labeled_from_wiktionary_value(tmp_path):
    p = tmp_path / "d.ltsv"
    p.write_text("surface:桜\tpron:さくら_0\tpos:名詞,普通名詞,一般,*,*,*\tkeihan_accent:H2\n", encoding="utf-8")
    lex = load_lexicon(p, heldout_readings={"さくら"})
    # 辞書に Wiktionary の値があっても heldout の読みなので使われず、規則（L0）になる
    assert label_sentence("桜(^さくら)", lex, RULES) == "桜(^Lさくら)"
    lex2 = load_lexicon(p)
    assert label_sentence("桜(^さくら)", lex2, RULES) == "桜(^さく!ら)"


def test_goshu_keyed_by_surface_and_reading_requires_reading_match():
    g = {("電話", "でんわ"): "漢"}
    assert label_sentence("電(^でん)話(わ)", {}, RULES, goshu=g) == "電(^Lでん)話(わ)"
    # 読みが違えば（別語）例外にしない
    assert label_sentence("電(^でん)話(は)", {}, RULES, goshu=g) == "電(^でん)話(は)"


def test_main_without_public_model_stops_early(monkeypatch, capsys, tmp_path):
    from keihan_tools import evaluate as ev
    from keihan_tools import silver

    args = ["--input", str(tmp_path / "in.txt"), "--dic", str(tmp_path / "dic.ltsv"),
            "--source", "s", "--out", str(tmp_path / "out")]
    monkeypatch.delenv(ev.MODEL_ENV, raising=False)
    with pytest.raises(SystemExit) as e:
        silver.main(args)
    assert e.value.code == 2
    assert ev.MODEL_ENV in capsys.readouterr().err
    missing = tmp_path / "no_such_model.bin"
    monkeypatch.setenv(ev.MODEL_ENV, str(missing))
    with pytest.raises(SystemExit) as e:
        silver.main(args)
    assert e.value.code == 2
    assert str(missing) in capsys.readouterr().err
    assert not (tmp_path / "out").exists()


def test_escaped_brackets_in_surfaces_are_kept():
    # 1 段目の mcorpus は表層の ( ) { } \ を \ でエスケープする（例: 全角括弧は \( \) に正規化される）
    line = r"年(ねん)\({sil-s}平成(^へーせー)年(ねん)\){sil-s}、{sil-m}全国(^ぜ!んこく)"
    out = label_sentence(line, {}, RULES)
    assert r")\({sil-s}平成(" in out
    assert r"(ねん)\){sil-s}、{sil-m}全国(" in out
    out2 = label_sentence(r"は(^わ) \{(ちゅーかっこひらく)大(だい)\}{} 都市(^と!し)\\(^ばっくすら!っしゅ)", {}, RULES)
    assert out2.startswith(r"は(") and r") \{(" in out2 and r"\}{} 都市(" in out2 and r")\\(" in out2


def test_escaped_empty_brackets_at_end_are_kept():
    # 全角の空の括弧「（）」は \({sil-s}\){sil-s} になる。エスケープの途中から読みの括弧を探さないこと
    line = r"河口(^かこー)\({sil-s}\){sil-s}。{sil-m}"
    assert label_sentence(line, {}, RULES).endswith(r")\({sil-s}\){sil-s}。{sil-m}")


def test_escaped_brace_surface_used_for_lexicon_lookup():
    lex = {("a}b", "えーびー"): "H1"}
    assert label_sentence("a\\}b(^えーびー)", lex, RULES) == "a\\}b(^え!ーびー)"


# --- 変換器のモード（E2b） ---
from keihan_tools.converter import WordInfo  # noqa: E402

FUNC = WordInfo(1, "和", "助詞")
AUX = WordInfo(1, "和", "助動詞")
NOUN = WordInfo(1, "和", "名詞")
INFOS = {"が": FUNC, "を": FUNC, "で": FUNC, "と": FUNC, "まし": AUX, "た": AUX}


def _info(s):
    return INFOS.get(s, NOUN)


def _fake_tagger(text):
    """INFOS の語を最長一致で切り出し（品詞は INFOS）、それ以外は 1 字ずつ名詞にする偽の MeCab。"""
    out, i = [], 0
    keys = sorted(INFOS, key=len, reverse=True)
    while i < len(text):
        k = next((k for k in keys if text.startswith(k, i)), None)
        if k:
            out.append((k, INFOS[k].upos))
            i += len(k)
        else:
            out.append((text[i], "名詞"))
            i += 1
    return out


class StubConv:
    def __init__(self, table):
        self.table = table
        self.calls = []

    def predict(self, surface, reading, m, acc, pos, info):
        self.calls.append((surface, reading, m, acc, pos))
        return self.table[(surface, m, acc)]


def test_converter_applied_to_content_word_without_trailing_particle():
    conv = StubConv({("橋", 2, 2): "L2"})
    assert label_sentence("橋(^はし!)が(が)", {}, RULES, converter=conv, info=_info, tagger=_fake_tagger) == "橋(^Lはし!)が(が)"
    assert conv.calls == [("橋", "はし", 2, 2, "名詞")]


def test_lexicon_still_has_priority_over_converter():
    conv = StubConv({})
    lex = {("桜", "さくら"): "H2"}
    assert label_sentence("桜(^さくら)が(が)", lex, RULES, converter=conv, info=_info, tagger=_fake_tagger) == "桜(^さく!ら)が(が)"
    assert conv.calls == []


def test_converter_compound_keeps_front_register():
    conv = StubConv({("駐輪場", 6, 0): "H0", ("駐輪", 4, 0): "L0"})
    out = label_sentence("駐輪(^ちゅーりん)場(じょー)で(で)", {}, RULES, converter=conv, info=_info, tagger=_fake_tagger)
    assert out == "駐輪(^Lちゅーりん)場(じょー)で(で)"


def test_converter_keeps_tokyo_nucleus_when_it_is_in_the_tail():
    # 東京の核が内容語（書き）より後ろ（まし）にあるとき: 核の位置は東京のまま、式は内容語に当てた変換器から
    conv = StubConv({("書き", 2, 0): "L0"})
    out = label_sentence("書き(^かき)まし(ま!し)た(た)", {}, RULES, converter=conv, info=_info, tagger=_fake_tagger)
    assert out == "書き(^Lかき)まし(ま!し)た(た)"
    assert conv.calls == [("書き", "かき", 2, 0, "名詞")]


def test_tail_nucleus_is_not_shifted_onto_a_particle():
    # 中心となり: 東京の核が なり にあるとき、句全体に変換器を当てて核が と にずれることはない
    conv = StubConv({("中心", 4, 0): "H0"})
    infos = dict(INFOS, なり=WordInfo(1, "和", "動詞"))
    out = label_sentence("中心(^ちゅーしん)と(と)なり(な!り)", {}, RULES, converter=conv,
                         info=lambda s: infos.get(s, NOUN), tagger=_fake_tagger)
    assert out == "中心(^ちゅーしん)と(と)なり(な!り)"


def test_converter_never_yields_l1_from_register_preservation():
    conv = StubConv({("駐輪場", 6, 1): "H1", ("駐輪", 4, 1): "L2"})
    out = label_sentence("駐輪(^ちゅ!ーりん)場(じょー)", {}, RULES, converter=conv, info=_info, tagger=_fake_tagger)
    assert "^L" not in out  # L1 になる組み合わせは句全体の値（H1）を使う


def test_run_silver_passes_converter_to_label_sentence(monkeypatch):
    from keihan_tools import silver

    monkeypatch.setattr(silver, "_stage1", lambda chunk: ["橋(^はし!)が(が)" for _ in chunk])
    conv = StubConv({("橋", 2, 2): "L2"})
    out = silver.run_silver(["橋が"], {}, RULES, workers=1, converter=conv, info=_info, tagger=_fake_tagger)
    assert out == ["橋(^Lはし!)が(が)"]


def test_converter_span_ends_at_first_function_word():
    # 中心となり: と（助詞）の後に動詞（なり）が続いても、内容語は 中心 まで
    conv = StubConv({("中心", 4, 0): "H0"})
    infos = dict(INFOS, なり=WordInfo(1, "和", "動詞"), と=FUNC)
    out = label_sentence("中心(^ちゅーしん)と(と)なり(なり)", {}, RULES, converter=conv, info=lambda s: infos.get(s, NOUN),
                       tagger=_fake_tagger)
    assert out == "中心(^ちゅーしん)と(と)なり(なり)"
    assert conv.calls == [("中心", "ちゅーしん", 4, 0, "名詞")]



# --- E2b 修正 1: 機能語の判定は文脈の中の MeCab（単独で解析すると が/て/で が接続詞などになる） ---
from keihan_tools.silver import function_token_mask  # noqa: E402


def test_function_mask_uses_aligned_nodes_in_context():
    nodes = [("橋", "名詞"), ("が", "助詞"), ("架かる", "動詞")]
    mask = function_token_mask([("", "橋"), ("", "が"), ("", "架かる")], lambda text: nodes, frozenset())
    assert mask == [False, True, False]


def test_function_mask_falls_back_to_closed_list_when_boundaries_differ():
    # MeCab が「食べたい」を 1 ノードにした（トークンの境界と合わない）-> 閉じたリストで判定
    nodes = [("食べたい", "形容詞"), ("。", "補助記号")]
    mask = function_token_mask([("", "食べ"), ("", "たい"), ("。", "")], lambda text: nodes, frozenset({"たい"}))
    assert mask == [False, True, False]


def test_function_mask_skips_leading_symbols():
    nodes = [("、", "補助記号"), ("駅", "名詞"), ("で", "助詞")]
    assert function_token_mask([("、", "駅"), ("", "で")], lambda text: nodes, frozenset()) == [False, True]


def test_function_words_list_has_core_particles_and_auxiliaries():
    from keihan_tools.silver import load_function_words

    fw = load_function_words()
    for w in ("が", "で", "て", "から", "まで", "より", "ない", "ば", "ず", "ぬ", "たい", "まし", "た", "じゃ"):
        assert w in fw
    assert "橋" not in fw and "する" not in fw


def test_build_function_words_from_unidic_pos(tmp_path):
    from keihan_tools.silver import build_function_words

    p = tmp_path / "d.ltsv"
    p.write_text("surface:が\tpos:助詞,格助詞,*,*,*,*\n"
                 "surface:が\tpos:接続詞,*,*,*,*,*\n"
                 "surface:ない\tpos:助動詞,*,*,*,助動詞-ナイ,終止形-一般\n"
                 "surface:橋\tpos:名詞,普通名詞,一般,*,*,*\n"
                 "surface:ノ\tpos:助詞,格助詞,*,*,*,*\n", encoding="utf-8")
    assert build_function_words(p) == ["が", "ない"]  # 平仮名だけ、助詞か助動詞の項目を持つもの


class AnyConv:
    def __init__(self):
        self.calls = []

    def predict(self, surface, reading, m, acc, pos, info):
        self.calls.append(surface)
        return "H0"


@pytest.mark.parametrize("line,word", [
    ("橋(^はし!)が(が)", "橋"),
    ("駅(^えき)で(で)", "駅"),
    ("食べ(^たべ)て(て)", "食べ"),
    ("学校(^がっこー)から(から)", "学校"),
    ("東京(^とーきょー)まで(まで)", "東京"),
    ("行か(^いか)ない(ない)", "行か"),
    ("会社(^かいしゃ)より(より)", "会社"),
    ("行け(^いけ)ば(ば)", "行け"),
])
def test_real_mecab_ends_content_word_before_function_word(line, word):
    pytest.importorskip("MeCab")
    conv = AnyConv()
    label_sentence(line, {}, RULES, converter=conv)  # 既定の info / tagger（unidic-lite）
    assert conv.calls == [word]


# --- E2c: 1 段目のトークンの表層だけで機能語を決める表（C++ と同じ判定） ---
from keihan_tools.silver import (  # noqa: E402
    build_function_surface_table,
    function_surface_counts,
    read_function_surfaces,
    surface_function_mask,
    write_function_surfaces,
)


def test_function_surface_counts_only_tokens_inside_a_phrase():
    # 橋(^はし)が(が) / 架かる(^かかる)し(し): 句頭のトークン（^ で始まる）は数えない
    nodes = {"橋が架かるし": [("橋", "名詞"), ("が", "助詞"), ("架かる", "動詞"), ("し", "助詞")],
             "勉強して": [("勉強", "名詞"), ("し", "動詞"), ("て", "助詞")]}
    counts = function_surface_counts(["橋(^はし)が(が)架かる(^かかる)し(し)", "勉強(^べんきょー)し(し)て(て)"],
                                     lambda text: nodes[text], frozenset())
    assert counts == {"が": [1, 1], "し": [1, 2], "て": [1, 1]}


def test_function_surfaces_tsv_round_trip(tmp_path):
    p = tmp_path / "f.tsv"
    write_function_surfaces({"ノ": (True, 3, 4), "し": (False, 1, 9)}, p, source="テスト")
    assert read_function_surfaces(p) == {"ノ": True, "し": False}
    assert p.read_text(encoding="utf-8").startswith("# ")


def test_surface_function_mask_uses_table_then_closed_list():
    mask = surface_function_mask({"し": False, "ノ": True}, frozenset({"し", "が"}))
    assert mask([("", "勉強"), ("", "し"), ("", "が"), ("", "ノ"), ("、", "て")]) == [False, False, True, True, False]


def test_label_sentence_takes_a_function_mask_instead_of_mecab():
    conv = StubConv({("勉強し", 5, 0): "H0", ("勉強", 4, 0): "H0"})

    def no_tagger(text):
        raise AssertionError("MeCab を使わない")

    out = label_sentence("勉強(^べんきょー)し(し)て(て)", {}, RULES, converter=conv, info=_info, tagger=no_tagger,
                         function_mask=surface_function_mask({"し": False}, frozenset({"し", "て"})))
    assert out == "勉強(^べんきょー)し(し)て(て)"
    # し は表で内容語なので内容語の部分は 勉強し（式は前部の 勉強 から）
    assert conv.calls == [("勉強し", "べんきょーし", 5, 0, "名詞"), ("勉強", "べんきょー", 4, 0, "名詞")]


# --- E2c 修正 1: 無音の単位（sil-*）は句に入れない（C++ はアクセントの無い部分を句に入れない） ---
SIL_LINE = "836(^はち さ!ん ^ろく!)-(の sil-s)"


def test_silence_unit_is_not_a_mora_of_the_phrase_in_converter_mode():
    conv = StubConv({("836", 4, 3): "H2", ("836", 2, 2): "H2", ("836-", 3, 2): "H2"})
    out = label_sentence(SIL_LINE, {}, RULES, converter=conv, info=_info,
                         function_mask=lambda pieces: [False] * len(pieces))
    assert "sil-s)" in out and "si!l" not in out
    # 2 つ目の句（ろく の）: 拍は ろく + の の 3 拍。sil-s は読みにも拍にも入らない
    assert ("836-", "ろくの", 3, 2, "名詞") in conv.calls
    assert all("sil" not in c[1] for c in conv.calls)


def test_silence_unit_is_not_a_mora_of_the_phrase_in_rules_mode():
    out = label_sentence(SIL_LINE, {}, RULES)
    assert out.endswith("(の sil-s)") or out.endswith("(の! sil-s)")


def test_token_with_a_silence_unit_counts_as_wholly_in_the_phrase():
    # が の後ろに無音が付いていても、アクセントのある部分がすべて句の中なら機能語として内容語を区切る
    conv = StubConv({("橋", 2, 2): "L2"})
    out = label_sentence("橋(^はし!)が(が sil-s)", {}, RULES, converter=conv, info=_info,
                         function_mask=lambda pieces: [False, True])
    assert out == "橋(^Lはし!)が(が sil-s)"
    assert conv.calls == [("橋", "はし", 2, 2, "名詞")]


def test_nucleus_after_a_zero_mora_content_word_is_never_l1():
    # 内容語の拍が 0 で東京の核が 1 拍目（後ろのが）にあるとき、L1 にせず H1 にする
    conv = StubConv({("ぁ", 0, 0): "L0"})
    out = label_sentence("ぁ(^ぁ)が(が!)", {}, RULES, converter=conv, info=_info,
                         function_mask=lambda pieces: [False, True])
    assert out == "ぁ(^ぁ)が(が!)"


def test_keep_tokyo_nucleus_after_content_word():
    from keihan_tools.silver import keep_tokyo_nucleus_after_content_word as keep

    assert keep("L0", 1) == "H1"
    assert keep("L0", 3) == "L3"
    assert keep("H2", 1) == "H1"


# --- E2c 修正 1: 機能語の表は、片側の正確な二項検定（0.5 に対して p<0.05）で閉じたリストを上書きするときだけ ---
def test_binomial_p_one_sided():
    from keihan_tools.silver import binomial_p_one_sided

    assert binomial_p_one_sided(5, 5) == 0.5 ** 5
    assert abs(binomial_p_one_sided(3, 8) - binomial_p_one_sided(5, 8)) < 1e-15  # 多数の側で測る
    assert binomial_p_one_sided(0, 2) == 0.25
    assert binomial_p_one_sided(4, 8) >= 0.5


def test_function_surface_table_overrides_only_when_binomial_test_rejects_half():
    counts = {"し": [1, 9], "ねん": [3, 8], "はっ": [0, 2], "やろう": [0, 2], "ノ": [5, 5],
              "ノノ": [3, 4], "より": [956, 2251], "が": [5, 5]}
    table = build_function_surface_table(counts, frozenset({"し", "ねん", "はっ", "やろう", "より", "が"}),
                                         alpha=0.05)
    # し: 1/9 は p=0.0195 で内容語。ノ: 5/5 は p=0.031 で機能語。より: 956/2251 は p<0.05 で内容語。
    # ねん 3/8・はっ 0/2・やろう 0/2・ノノ 3/4 は p>=0.05 で閉じたリストのまま。が はリストと同じ
    assert table == {"し": (False, 1, 9), "ノ": (True, 5, 5), "より": (False, 956, 2251)}
