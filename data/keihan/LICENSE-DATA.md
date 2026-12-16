# データのライセンスと帰属

このフォーク（[ayutaz/mecari](https://github.com/ayutaz/mecari)）の京阪式アクセントのデータについて、ライセンスと帰属をファイルごとにまとめます。

- **コード**（C++、Python、TypeScript、スクリプト）は Apache License 2.0 です（リポジトリ直下の `LICENSE`）。
- **データ**は下の表のとおりです。主に CC BY-SA 4.0 です。
- 京阪モデルと学習データの全体像は [`docs/keihan/MODEL_CARD.md`](../../docs/keihan/MODEL_CARD.md) にあります。

CC BY-SA 4.0: クリエイティブ・コモンズ 表示-継承 4.0 国際、https://creativecommons.org/licenses/by-sa/4.0/deed.ja 。
CC BY-SA 4.0 のデータを再配布・改変するときは、同じ CC BY-SA 4.0 の条件で提供し、下の帰属表示を残してください。

## 一覧

| ファイル | 元になったもの | ライセンス |
|---|---|---|
| `wiktionary/keihan_entries.tsv`、`pairs.tsv`、`split.tsv` | Wiktionary | CC BY-SA 4.0 |
| `rules/tokyo_to_keihan.tsv`、`rules/tokyo_to_keihan_rules.cc`、`rules/metrics.json`（B2 の規則表とその数字） | Wiktionary の train 側 | CC BY-SA 4.0（`.cc` のコードの部分は Apache License 2.0） |
| `rules/converter.json`、`rules/converter_cpp.json`、`rules/converter_metrics.json`（変換器の重みと交差検証の数字） | Wiktionary の train 側 | CC BY-SA 4.0 |
| `rules/function_words.txt` | UniDic | BSD-3-Clause（UniDic） |
| `rules/function_surfaces.tsv` | Wikipedia の文で数えた回数と UniDic のリスト | CC BY-SA 4.0（保守的な扱い）。UniDic の部分は BSD-3-Clause も |
| `rules/ruibetsu_sources.md` | 外部のウェブページに書かれた事実（類と高低の型）の要約と出典 | CC BY-SA 4.0（要約の文章）。短い引用 2 か所の権利は出典の著作者にある（下記） |
| `gen/gate.json`、`gen/mass_manifest.json` | 生成元を選ぶ関門の結果と、量産した文の件数・選別の記録（文の本文は含まない） | CC BY-SA 4.0 |
| `gen/codex.jsonl` | Codex（OpenAI）が書いた大阪弁の文 1,525 件: CPJD の標準語の文（common_set1）の書き換え 240 件（`meta.input` に元の文）と自由作文 1,285 件 | CC BY-SA 4.0（CPJD の継承として扱う。下の「生成文」） |
| `gen/codex_wiki_index.json` | Wikipedia の文の書き換え 3,687 件の索引（`input_id` と入力・出力の SHA-256。文の本文は含まない） | CC BY-SA 4.0 |
| `gen/pilot/`、`gen/rules/` | 試作の文（Codex、gpt-oss-120b、Qwen3-Swallow-32B-RL-v0.2、Gemma 4 の各 10 文）と指示文（CPJD の対訳の見本を含む）、Codex と gpt-oss-120b の変換規則表 | CC BY-SA 4.0（CPJD の継承として扱う。下の「生成文」） |
| `train/*_manifest.json` | 学習データの件数と sha256（文の本文は含まない） | CC BY-SA 4.0 |
| `eval/claude_eval_sentences.jsonl` | Claude が書いた評価専用の文 | CC BY-SA 4.0 |
| `eval/claude_eval_b0.mcorpus` | 上の文に B0（公開モデル + B2 の規則表）を当てたもの | CC BY-SA 4.0 |
| `eval/heldout_word_metrics.json` | Wiktionary の held-out での正解率（数字だけ） | CC BY-SA 4.0 |
| `mecari/keihan/tokyo_to_keihan_converter.cc` の埋め込みデータ（`kIntercept`、`kWeights`、`kFunctionSurfaces`） | 変換器の重み、機能語の表層 | CC BY-SA 4.0、UniDic の部分は BSD-3-Clause も（コードの部分は Apache License 2.0） |
| `mecari/keihan/tokyo_to_keihan_rules.cc` の埋め込みの表（`kTable`） | B2 の規則表 | CC BY-SA 4.0（コードの部分は Apache License 2.0） |
| `mecari/keihan/testdata/converter_golden_words.tsv`、`converter_golden_sentences.tsv` | train 側の対・評価文と変換器のラベル | CC BY-SA 4.0 |
| `mecari/keihan/testdata/` のそれ以外（`*.mcorpus`、`*_dic.ltsv`） | テスト用に手で書いた小さな値（実際のアクセントの主張ではない） | Apache License 2.0 |
| `tools/keihan/review/c2_review_items.jsonl` | 確認ページ用の項目。Codex の規則表、4 つの生成元の試作の出力、CPJD の標準語の文を元にした書き換え | CC BY-SA 4.0 |
| `tools/keihan/review/review_items.eval_sentence.jsonl` | 評価文と B0 の高低 | CC BY-SA 4.0 |
| 京阪モデル `keihan_e2b_fix1_full_keep.model`（GitHub Release の資産。git には無い） | 下の「京阪モデル」 | CC BY-SA 4.0 |

## Wiktionary（`data/keihan/wiktionary/`）

`keihan_entries.tsv`、`pairs.tsv`、`split.tsv` は、日本語版ウィクショナリー（ja.wiktionary）の記事から抽出した、京阪式アクセントの記述と東京式の核の派生物です。

- ライセンス: CC BY-SA 4.0
- 帰属: ja.wiktionary の編集者（ja.wiktionary contributors）
- 出典: https://ja.wiktionary.org/ （記事の履歴ページに編集者の一覧があります）
- 取得元: jawiktionary-latest-pages-articles.xml.bz2（ダンプ日 2026-12-01）
  https://dumps.wikimedia.org/jawiktionary/latest/
- 改変:
  - テンプレート `{{ja-accent-common|region=京阪|...}}` から、読みと上野式ラベル（H0, H1, L0, L2 など）を機械的に抽出しました。
  - `{{ja-pron|...|acc=...}}` からは、東京式の核を抽出しました。
  - 読みの単位で train / heldout に分割しました。

## B2 の規則表（`data/keihan/rules/tokyo_to_keihan.tsv`、`tokyo_to_keihan_rules.cc`、`metrics.json`）

- 中身: 上の Wiktionary の train 側の対だけから作った多数決規則（拍数区分 × 東京の型 → 京阪式ラベル）と、その正解率です。
- ライセンス: Wiktionary の派生物なので CC BY-SA 4.0 です。帰属は上記のとおり。
- 埋め込み: `keihan_tools.rules.write_cpp_table` が同じ表を C++ のソースに書き出します。
  - 書き出し先は `data/keihan/rules/tokyo_to_keihan_rules.cc` と、同じ内容の `mecari/keihan/tokyo_to_keihan_rules.cc` です。
  - ソースの中の表（`kTable`）は CC BY-SA 4.0、それ以外のコードは Apache License 2.0 です。ソースの先頭のコメントにも書いてあります。

## 東京式 -> 京阪式の変換器の重み（`data/keihan/rules/converter.json`）

- 中身: `keihan_tools.converter` の多項ロジスティック回帰の重みです。
- 学習: 上記の Wiktionary のデータ（`pairs.tsv` の train 側 3,362 対）だけで学習しました。
- ライセンス: その派生物なので、同じく CC BY-SA 4.0 で提供します。
- 帰属: ja.wiktionary の編集者（ja.wiktionary contributors）。出典と取得元は上記のとおり。
- 改変:
  - 読み・拍数・東京の核・品詞と、MeCab（unidic-lite）で表層を解析した語種などを特徴にして学習し、重みを JSON に保存しました。
  - 交差検証の数字と設定は `data/keihan/rules/converter_metrics.json`（CC BY-SA 4.0）です。

## 閉じた機能語のリスト（`data/keihan/rules/function_words.txt`）

- 中身: UniDic の見出しのうち、品詞の第 1 階層が助詞か助動詞の項目を持つ、平仮名だけの表層の一覧です。
- 作り方: `keihan_tools.silver.build_function_words` で機械的に取り出しました。
- 元の UniDic: unidic-cwj-3.1.1。BSD-3-Clause / GPL / LGPL の三つから BSD-3-Clause を選択しました。
- 著作権表示と許諾文の全文は、この文書の最後にあります。

## C++ に移した変換器（`data/keihan/rules/converter_cpp.json`、`mecari/keihan/tokyo_to_keihan_converter.cc`）

- 中身: `keihan_tools.converter fit-cpp` で学習した、多項ロジスティック回帰の重みです。
  - 学習には、上記の Wiktionary のデータ（`pairs.tsv` の train 側 3,362 対）だけを使いました。
  - 特徴は表層・読み・拍数・東京の核だけです（品詞と MeCab は使いません）。
- ライセンス: Wiktionary の派生物なので CC BY-SA 4.0 で提供します。
- 帰属: ja.wiktionary の編集者（ja.wiktionary contributors）。出典と取得元は上記のとおり。
- 改変:
  - 重みを JSON に保存しました（`converter_cpp.json`）。
  - `keihan_tools.converter_cpp generate` で、同じ値を C++ のソースに書き出しました（`mecari/keihan/tokyo_to_keihan_converter.cc` の `kIntercept` と `kWeights`）。
  - このファイルのそれ以外の部分（特徴の取り出しなどのコード）は Apache License 2.0 です。
- 同じソースの `kFunctionSurfaces` は、`function_words.txt`（UniDic、BSD-3-Clause）に、下の `function_surfaces.tsv` の判定を当てた一覧です。
- 突き合わせ用のデータ: Python と C++ の突き合わせに使う次の 2 つは、どちらも CC BY-SA 4.0 です。
  - `mecari/keihan/testdata/converter_golden_words.tsv`: train 側の対（ページ名・読み・拍数・東京の核）と、変換器のラベルを含みます。
  - `converter_golden_sentences.tsv`: 評価文の 1 段目の出力と、変換器のラベルを含みます。

## 機能語の表層の表（`data/keihan/rules/function_surfaces.tsv`）

- 作り方（`keihan_tools.converter_cpp function-table` で機械的に作成）:
  1. Wikipedia 日本語版の 50,000 文（B5 の銀コーパスの入力）を、公開モデルで分割する。
  2. 句の中のトークンを、MeCab（unidic-lite。UniDic は BSD-3-Clause を選択）で文脈の中で解析し、助詞・助動詞かを数える。
  3. 表層ごとに、多数の側が `function_words.txt` と違い、かつ 0.5 に対する片側の正確な二項検定で p < 0.05 のものだけを残す。
- 中身は表層と回数だけで、文の本文は含みません。
- ライセンス: 文の本文を含まないので、Wikipedia の文章の複製ではありません。ただし保守的に CC BY-SA 4.0（帰属: Wikipedia 日本語版の執筆者）として扱います。
- 使い道: C++ の変換器のモードは、この表と `function_words.txt` で句の中の機能語を決めます（公開モデルの出力には品詞が無いため）。

## 類別語彙の文献の事実の要約（`data/keihan/rules/ruibetsu_sources.md`）

- 中身: 外部のウェブページ「京都アクセントと東京アクセントとの関係～類別語彙表」（https://www.akenotsuki.com/kyookotoba/accent/taihi.html ）に書かれた事実（類・高低の型・例語、対応の適用範囲）を、こちらの言葉と記法で要約し、出典を示したものです。出典の表や本文は写していません。
- 規則表と変換器には取り込んでいません。比較のための参考資料です。
- 権利: 要約の文章は CC BY-SA 4.0 で提供します。「」で示した短い引用（2 か所、出典の節を明記）の権利は出典の著作者にあり、このリポジトリのライセンスで再許諾するものではありません。
- 2026-12-16 に、以前の版（出典の表と本文の転記）を事実の要約に書き換えました。以前の版は git の履歴に残っています。

## 学習データの manifest（`data/keihan/train/*_manifest.json`）

- 中身: 京阪モデルの学習データの、出典ごとの件数・分割・sha256・付与器と辞書の sha256 です。
- 文の本文（Wikipedia の文、Codex の文、CPJD の文）は含みません。学習データの本文はリポジトリにも Release にも入れていません（Codex の文のうち 1,525 件は、学習データとは別に `data/keihan/gen/codex.jsonl` にあります）。
- ライセンス: CC BY-SA 4.0。

## 評価データ（`data/keihan/eval/`）

- `claude_eval_sentences.jsonl`: Claude（Anthropic）がこのフォークのために書いた、大阪弁の口語の評価専用の文 100 件です。学習には使いません（各行 `train_forbidden: true`）。
- `claude_eval_b0.mcorpus`: 上の文の B0 で、Wiktionary 由来の B2 の規則表を当てたものです。
- `heldout_word_metrics.json`: Wiktionary の held-out での正解率の数字です。
- ライセンス: このディレクトリのデータは、まとめて CC BY-SA 4.0 で提供します。

## 生成文（`data/keihan/gen/`）

- 書いたもの: Codex（`codex exec`、OpenAI）と、試作だけ 3 つのオープンモデル（Apache-2.0）。Claude は指示文とコードだけを書きました。
- 書き換えの課題は CPJD の標準語の文（common_set1、CC BY-SA 4.0）を元にし、指示文には CPJD の大阪弁話者の対訳を見本として入れました。
  そのため、このディレクトリの文は CC BY-SA 4.0 として扱います。帰属: CPJD（下の「CPJD」）。
- Codex の出力の利用は OpenAI の利用規約にもよります。
- Wikipedia の文を書き換えた 3,687 件は、再配布しないので置いていません（索引だけ）。
- 詳しくは [`gen/README.md`](gen/README.md)。

## 確認ページの項目（`tools/keihan/review/`）

- `c2_review_items.jsonl` の中身:
  - Codex の規則表の一部。
  - 4 つの生成元（Codex、gpt-oss-120b、Qwen3-Swallow-32B-RL-v0.2、Gemma 4）の試作の出力。
- 書き換えの課題は、CPJD の標準語の文（common_set1、CC BY-SA 4.0）を元にしています。そのため、このファイルは CC BY-SA 4.0 として扱います。
  - 帰属: CPJD（下の「CPJD」）。
- 確認は行われず、学習にも使っていません。
- `review_items.eval_sentence.jsonl` は、評価文と B0 の高低を含みます。CC BY-SA 4.0 です。

## 京阪モデル（`keihan_e2b_fix1_full_keep.model`、GitHub Release の資産）

- ライセンス: CC BY-SA 4.0。
- 元になった継承（ShareAlike）の条件のある資料:
  - Wiktionary 由来の辞書値と銀ラベル。
  - CPJD の大阪弁話者の文（CC BY-SA 4.0。帰属は下の「CPJD」）。
  - Wikipedia 日本語版の文と、その Codex による書き換え（帰属: Wikipedia 日本語版の執筆者）。
- 埋め込みの資源: モデルには学習時の辞書（UniDic 由来、BSD-3-Clause）と、学習用の資源が入っています。
  - Mozc のオープンソース辞書（BSD-3-Clause、IPAdic の表示を含む）から作った数詞の接尾辞の表。
  - 本家の金額・時刻の表と外国語 → かなのモデル（Apache License 2.0）。
- これらの著作権表示と許諾文は、Release でモデルと一緒に配る通知のファイルにあります。
- 詳細は [`docs/keihan/MODEL_CARD.md`](../../docs/keihan/MODEL_CARD.md) の「ライセンスと帰属」にあります。

## CPJD

- CPJD: Crowdsourced Parallel Speech Corpus of Japanese Dialects ver.1（テキストのみ）。高道 慎之介・猿渡 洋（東京大学）。CC BY-SA 4.0。
- コーパスのページ: https://sites.google.com/site/shinnosuketakamichi/research-topics/cpjd_corpus
- 文献: Shinnosuke Takamichi and Hiroshi Saruwatari, "CPJD Corpus: Crowdsourced Parallel Speech Corpus of Japanese Dialects", LREC 2018（ACL Anthology L18-1067、https://aclanthology.org/L18-1067/）。
- 使ったもの: 大阪弁話者（M003）の 250 文（学習）と、標準語の文（common_set1。Codex の書き換えの元、確認ページの項目）。

## バイナリ（`mecari_analyze_main`、ウェブデモの WASM）

これらのバイナリは、上の変換器の重みと B2 の規則表を C++ のソースとして埋め込みます。したがって、ビルドしたバイナリを配ると、埋め込みのデータを CC BY-SA 4.0 の条件で頒布することになります。

- 帰属を表示してください。
- 改変したデータは CC BY-SA 4.0 で提供してください。
- コードの部分は Apache License 2.0 のままです（リポジトリ直下の `NOTICE`）。

## UniDic の著作権表示と許諾文（BSD-3-Clause）

unidic-cwj-3.1.1 に同梱の `BSD` ファイルの全文です。

```
Copyright (c) 2011-2021, The UniDic Consortium
Copyright (c) 2022, Teruaki Oka
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are
met:

 * Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.

 * Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the
   distribution.

 * Neither the name of the UniDic Consortium nor the names of its
   contributors may be used to endorse or promote products derived
   from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

unidic-lite（UniDic 2.1.2）は、MeCab の辞書として Python の解析にだけ使いました（同じく BSD-3-Clause）。
