# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
import json

import pytest

from keihan_tools.e2_data import (assemble, eval_overlap, has_l1, load_cpjd_osaka, ngram_set, split_records,
                                  write_mcorpus)


def _jsonl(path, recs):
    path.write_text("\n".join(json.dumps(r, ensure_ascii=False) for r in recs) + "\n", encoding="utf-8")
    return path


def fake_labeler(texts):
    return [f"{t}(^あ)" for t in texts]


EVAL = ["今日は会社休みや。", "駅前のラーメン屋、水曜日は定休日や。"]


def test_eval_overlap_10_chars():
    grams = ngram_set(EVAL, 10)
    assert eval_overlap("それで駅前のラーメン屋、水曜", grams)  # 「駅前のラーメン屋、水」10 字
    assert not eval_overlap("それで駅前のラーメン屋、行こか", grams)  # 「駅前のラーメン屋、」9 字
    assert not eval_overlap("駅前のラーメン屋", grams)  # 8 字
    assert eval_overlap("今日は会社休みや。", grams)  # 9 字の評価文は、文全体を含めば一致
    assert eval_overlap("なあ、今日は会社休みや。", grams)
    # 比べる前に句読点を除くので、「今日は会社休みや」を丸ごと含むこの文も一致（M10 で変えた）
    assert eval_overlap("今日は会社休みやで", grams)
    assert not eval_overlap("今日は会社やで", grams)
    assert not eval_overlap("全然関係ない文です。", grams)


def test_eval_overlap_normalizes_width_whitespace_and_punctuation():
    from keihan_tools.e2_data import normalize_for_overlap

    assert normalize_for_overlap("ＡＢＣ　１２３、「です」。！？・ ") == "ABC123です"
    grams = ngram_set(["駅前のラーメン屋、水曜日は定休日や。", "ＡＢＣＤＥＦＧＨＩＪ"], 10)
    assert eval_overlap("駅前の ラーメン屋…水曜日", grams)  # 空白・記号を挟んでも 10 字一致
    assert eval_overlap("駅前の「ラーメン屋」水曜", grams)
    assert eval_overlap("xABCDEFGHIJx", grams)  # 全角と半角（NFKC）
    assert not eval_overlap("駅前の ラーメン屋…", grams)  # 8 字


def test_eval_overlap_exactly_nine_is_not_overlap():
    grams = ngram_set(["あいうえおかきくけこさ"], 10)
    assert not eval_overlap("xあいうえおかきくけx", grams)  # 9 字
    assert eval_overlap("xあいうえおかきくけこx", grams)  # 10 字


def test_load_cpjd_osaka_strips_numbers(tmp_path):
    p = tmp_path / "transcript.txt"
    p.write_text("001: 最悪の結果やなかったらええんやけど。\n002: ツボバーで指圧しました。\n\n", encoding="utf-8")
    assert load_cpjd_osaka(p) == ["最悪の結果やなかったらええんやけど。", "ツボバーで指圧しました。"]


def test_has_l1():
    assert has_l1("箸(^Lは!し)")  # 低起で 1 拍目に核
    assert not has_l1("箸(^Lはし!)")  # L2
    assert not has_l1("箸(^は!し)")  # H1
    assert not has_l1("雨(^Lあめ)")


def test_split_records_is_deterministic_and_disjoint():
    recs = [{"text": f"文{i}", "source": "codex", "mcorpus": f"文{i}(^あ)"} for i in range(100)]
    tr1, dev1 = split_records(recs, 10, seed=7)
    tr2, dev2 = split_records(recs, 10, seed=7)
    assert [r["text"] for r in dev1] == [r["text"] for r in dev2]
    assert len(dev1) == 10 and len(tr1) == 90
    assert not ({r["text"] for r in tr1} & {r["text"] for r in dev1})


def test_write_mcorpus_returns_hash(tmp_path):
    recs = [{"mcorpus": "あ(^あ)"}, {"mcorpus": "い(^い)"}]
    info = write_mcorpus(recs, tmp_path / "x.mcorpus")
    assert (tmp_path / "x.mcorpus").read_text(encoding="utf-8") == "あ(^あ)\nい(^い)\n"
    assert info["lines"] == 2 and len(info["sha256"]) == 64


def _inputs(tmp_path):
    silver = _jsonl(tmp_path / "silver.jsonl", [
        {"text": f"ウィキの文{i}。", "source": "wikipedia", "mcorpus": f"ウィキの文{i}(^う)"} for i in range(30)
    ] + [{"text": "今日は会社休みや。", "source": "wikipedia", "mcorpus": "x(^x)"}])
    codex = _jsonl(tmp_path / "codex.jsonl", [
        {"text": f"大阪の文{i}やで。", "source": "codex", "generator": "codex"} for i in range(10)
    ] + [{"text": "大阪の文0やで。", "source": "codex"},  # 重複
         {"text": "あそこの駅前のラーメン屋、水曜日は休みやねん", "source": "codex"}])  # 評価文と 10 字以上一致
    cpjd = tmp_path / "cpjd_osaka.txt"
    cpjd.write_text("ほんまにええ天気やな。\n", encoding="utf-8")
    ev = _jsonl(tmp_path / "eval.jsonl", [{"id": f"ce{i}", "text": t, "source": "claude", "train_forbidden": True}
                                          for i, t in enumerate(EVAL)])
    return [silver, codex, cpjd], ev


def test_assemble_filters_labels_and_writes_manifest(tmp_path):
    inputs, ev = _inputs(tmp_path)
    out = tmp_path / "out"
    man = assemble(inputs, ev, out, labeler=fake_labeler, n_dev=5, n_step2=12, seed=1)
    assert man["claude_records"] == 0
    assert man["dropped"]["eval_overlap"] == {"wikipedia": 1, "codex": 1}
    assert man["dropped"]["duplicate"] == {"codex": 1}
    assert man["counts"] == {"codex": 10, "cpjd": 1, "wikipedia": 30}
    assert man["total"] == 41
    assert man["files"]["dev.mcorpus"]["lines"] == 5
    assert man["files"]["train.mcorpus"]["lines"] == 36
    assert man["files"]["train_step2.mcorpus"]["lines"] == 12
    assert sum(man["splits"]["train"].values()) == 36
    assert sum(man["splits"]["dev"].values()) == 5
    train = (out / "train.mcorpus").read_text(encoding="utf-8").splitlines()
    dev = (out / "dev.mcorpus").read_text(encoding="utf-8").splitlines()
    step2 = (out / "train_step2.mcorpus").read_text(encoding="utf-8").splitlines()
    assert not set(train) & set(dev)
    assert set(step2) <= set(train)
    assert "大阪の文3やで。(^あ)" in train + dev  # labeler で付与された
    saved = json.loads((out / "e2_manifest.json").read_text(encoding="utf-8"))
    assert saved == man


def test_assemble_rejects_claude_records(tmp_path):
    inputs, ev = _inputs(tmp_path)
    bad = _jsonl(tmp_path / "bad.jsonl", [{"text": "あ", "source": "claude"}])
    with pytest.raises(ValueError, match="claude"):
        assemble(inputs + [bad], ev, tmp_path / "out", labeler=fake_labeler, n_dev=5, n_step2=5)
    assert not (tmp_path / "out" / "train.mcorpus").exists()


def test_assemble_rejects_jmd(tmp_path):
    inputs, ev = _inputs(tmp_path)
    jmd = tmp_path / "jmd_osaka.txt"
    jmd.write_text("なんでやねん。\n", encoding="utf-8")
    with pytest.raises(ValueError, match="jmd"):
        assemble(inputs + [jmd], ev, tmp_path / "out", labeler=fake_labeler, n_dev=5, n_step2=5)


def test_assemble_drops_l1_labels(tmp_path):
    inputs, ev = _inputs(tmp_path)
    l1 = _jsonl(tmp_path / "l1.jsonl", [{"text": "箸。", "source": "codex", "mcorpus": "箸(^Lは!し)。"}])
    man = assemble(inputs + [l1], ev, tmp_path / "out", labeler=fake_labeler, n_dev=5, n_step2=5)
    assert man["dropped"]["l1_label"] == {"codex": 1}
