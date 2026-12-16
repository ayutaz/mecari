# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
from keihan_tools.wiktionary import KeihanEntry, parse_accent_template, split_entries


def labels(wt):
    return [(e.reading, e.label) for e in parse_accent_template(wt)]


def test_heiban_high_onset_is_h0():
    assert labels("{{ja-accent-common|region=京阪|h||あめ}}") == [("あめ", "H0")]


def test_atamadaka_two_mora_is_h1():
    assert labels("{{ja-accent-common|region=京阪|a|は|し}}") == [("はし", "H1")]


def test_heiban_low_onset_is_l0():
    assert labels("{{ja-accent-common|region=京阪|h|は|し}}") == [("はし", "L0")]


def test_odaka_low_onset_is_l_with_nucleus():
    assert labels("{{ja-accent-common|region=京阪|o|あ|め}}") == [("あめ", "L2")]


def test_nakadaka_low_onset():
    assert labels("{{ja-accent-common|region=京阪|n|あ|た|ま}}") == [("あたま", "L2")]


def test_katakana_normalised_and_non_keihan_ignored():
    wt = "{{ja-accent-common|region=北海道|a|こ|ーひー}} {{ja-accent-common|region=京阪|a|ペ|ージ}}"
    assert labels(wt) == [("ぺーじ", "H1")]


def test_page_and_pos_carried():
    wt = "===名詞===\n{{ja-accent-common|region=京阪|h||あめ}}"
    (e,) = parse_accent_template(wt, page="飴")
    assert e == KeihanEntry("あめ", "H0", "名詞", "飴")


def test_pos_from_template_heading():
    wt = "==={{noun}}===\n{{ja-accent-common|region=京阪|h||あめ}}"
    assert parse_accent_template(wt)[0].pos == "名詞"


def test_dash_variants_normalised_to_long_vowel_mark():
    for d in "－‐−ｰ":
        wt = "{{ja-accent-common|region=京阪|h||こ%sこー}}" % d
        assert labels(wt) == [("こーこー", "H0")]


def test_mora_counts():
    from keihan_tools.wiktionary import morae

    assert morae("きょう") == 2
    assert morae("がっこう") == 4
    assert morae("ほん") == 2
    assert morae("こーひー") == 4


def _entries(n):
    return [KeihanEntry(f"r{i // 2}", "H0", "", f"p{i}") for i in range(n)]


def test_split_by_reading_ratio_and_reproducible():
    es = _entries(10000)
    s = split_entries(es)
    assert s == split_entries(es)
    by = {}
    for e in es:
        by.setdefault(e.reading, set()).add(s[e.reading])
    assert all(len(v) == 1 for v in by.values())
    ratio = sum(1 for v in s.values() if v == "heldout") / len(s)
    assert abs(ratio - 0.2) <= 0.01
