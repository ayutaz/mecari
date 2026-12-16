# data/keihan/eval（評価専用・学習に使わない）

- `claude_eval_sentences.jsonl`: Claude が書いた大阪市内の口語の評価文 100 文。各行 `source: "claude"`, `train_forbidden: true`。**学習データに入れてはいけない**。
  - 項目: `id`, `text`, `reading`（公開モデルの読みを確認したもの。発音表記で「は」→「わ」、長音は「ー」）, `tags`, `focus`（特殊拍の核を見る語）, `source`, `train_forbidden`。
- `heldout_word_metrics.json`: Wiktionary の held-out（850 語）での語単位の正解率と、評価文 100 件の構造の検査の数字（本文なし）。`docs/keihan/MODEL_CARD.md` の数字の出典で、`tools/keihan/py/tests/test_model_card.py` がカードとの一致を確かめる。
- `claude_eval_b0.mcorpus`: 上の文の B0（公開モデル＋東京→京阪の規則変換）。文と同じ順。データ側の `keihan-eval phrase-baseline` で作った。確認ページの仮の値と、表層・読みの土台に使う。
- 以下はユーザーの確認結果から `python -m keihan_tools.eval_sentences gold` で作る（**使っていない・未作成**。人による評価は行わない（ユーザーが確認・評価をしないと決めた。2026-12-15）ので、確認結果も金データも無い。下の「採点する側への注意」と、金データでの採点 `keihan-eval phrase`・`evaluate.mora_pitch_acc`（B4b）も同じく使っていない）:
  - `gold_pitch.jsonl`: **確認結果そのもの（これが正）**。1 行 1 文: `id`, `text`, `moras`, `pitch`（拍ごとの H/L）, `starts`（句頭の拍の位置、0 始まり）, `ambiguous_final`（平板と句末核のどちらとも読める句の番号、0 始まり）。
  - `gold.mcorpus`: 上を mcorpus 記法にしたもの。句頭は確認者の `starts` だけで決め、B0 の句頭・核は使わない。句の最初の拍で高起／低起、句の中で最初に下がる直前の H を核にする。`ambiguous_final` の句は **平板として書いてある**。
  - `gold_sentences.txt`: 金データと同じ順の文（予測側はこの文から作れば行数が揃う）。

## 採点する側への注意
`gold.mcorpus` だけで採点してはいけない。高低が同じになる「平板」と「句末に核」は区別できないので、
採点は `gold_pitch.jsonl` を読み、`ambiguous_final` に入っている句では、予測の核が 0（平板）でも m（その句の拍数）でも正解として扱うこと。
句の位置は `starts`、句の拍数は次の句頭（最後の句は文の拍数）との差で求める。

## 公開モデルの指定（`KEIHAN_PUBLIC_MODEL`）
B0 を作る `keihan-eval phrase-baseline`・`keihan-eval word` と、銀データの `python -m keihan_tools.silver` は、公開モデル（東京式、`mecari_prons_pitch.bin`）で 1 段目の解析をする。モデルのパスに既定値はないので、環境変数で与える（`keihan-eval` は `--model` でもよい）。未設定か、ファイルが無いときは、そのことを書いたメッセージで止まる（rc=2）。

```
export KEIHAN_PUBLIC_MODEL=<公開モデルの dir>/mecari_prons_pitch.bin
cd tools/keihan/py
uv run keihan-eval phrase-baseline --input <1 行 1 文のテキスト> --out <出力.mcorpus>
```

解析には参照バイナリ（`mecari_analyze_main` とその runfiles）も要る。`keihan-eval` は `--bin-dir` で置き場所を指定できる（既定 `/root/keihan-work/ref-bin`。silver は既定の場所を使う）。
