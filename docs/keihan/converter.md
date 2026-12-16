# 東京式 -> 京阪式の変換器（C++、既定の京阪式の解析）

E2c で、学習した東京式 -> 京阪式の変換器を C++ に移し、京阪式の解析の既定を「1 段目（東京式の公開モデル）+ 変換器」にした。2 段目の京阪式モデルは使いたいときに指定する。E2b の判定（`training.md` の「E2b 修正 1」）を受けた作業。

データ・評価・限界・ライセンスのまとめは [`MODEL_CARD.md`](MODEL_CARD.md)。

## 使い方

```
mecari_analyze_main --model=<東京式のピッチモデル> --keihan ...                 # 既定: 変換器のモード
mecari_analyze_main --model=... --keihan_accent_model=<京阪式モデル> ...        # 2 段構成（予備は変換器）
mecari_analyze_main --model=... --keihan_mode=rules ...                         # B2 の規則表（比較用）
```

- `--keihan_mode` は `converter` / `two_stage` / `rules`。指定がなければ、2 段目のモデルがあるとき `two_stage`、ないとき `converter`。
- `--keihan`、`--keihan_mode`、`--keihan_accent_model` のどれも無ければ東京式で、出力は前と変わらない（互換ゲートで確かめた。`compat.md` の E2c の行）。
- `two_stage` で 2 段目の出力が使えない文は、その文だけ変換器のモードに落ちる（警告 `fell back to converter accents`）。以前は規則表に落ちていた。
- 変換（`converter`・`rules`、`two_stage` の予備も）のあとで句ごとに京阪式の高低になるか確かめ、ならない句（読みにかな以外や単独の小書きかながあり、変換器の拍の数え方と出力の拍の数え方がずれて核が拍のない部分に乗る、または低起で 1 拍目に核が来る句）はその句だけ H0 にする（`ResetInvalidKeihanPhrases`、Python では `converter_cpp.reset_invalid_phrases`）。以前はこのような句があると出力の書き出しで止まり、残りの文も出なかった。
- 誤った組み合わせ（`two_stage` でモデルなし、`converter`・`rules` でモデルあり、markup constraints、`--predict_accents=false`）はエラーで止まる。
- `--keihan_mode` と `--keihan_accent_model` は `--keihan` を含み、`--keihan=false` より優先する（どちらかがあれば `--keihan=false` でも京阪式）。absl のフラグでは明示の false と既定値を区別できないため、エラーにはせずこの優先順位を help に書いた。

## 変換器の中身

### 特徴（C++ で作れるものだけ）

公開モデルの出力には品詞が無い（ノード・辞書・`AnnotatedSentence` のどこにも無い）。E2b の変換器（`converter.json`、level 3）は MeCab の品詞・語種・ノード数を使うので、そのままは移せない。そこで 1 段目の出力から作れる特徴だけの 3 つの組を用意した。

| 組 | 特徴 |
|---|---|
| c1 | level 1 から品詞を除いたもの（東京式の型、拍数、核、核の型の組、末尾からの位置、先頭・末尾の拍、2 拍目の特殊拍、核の拍の特殊拍、文字種） |
| c2 | c1 + 先頭の漢字、末尾の漢字、それと東京式の型の組 |
| c3 | c2 + 表層の末尾（平仮名ならその字、それ以外は文字種）と東京式の型の組 |

- 品詞の対応: Wiktionary の品詞はすべて 1 つの区分（品詞なし）に写す。品詞は特徴に入らない。
- 学習は Wiktionary の train 側の対（3,362 対）だけ。ロジスティック回帰（scikit-learn、lbfgs、seed 20261216）。
- クラスは H6 まで、特徴の東京の核（`acc`）は 6 で頭打ち。内容語の中で東京の核が 7 拍目以降にあっても、その位置は保たれない（7 拍目以降の核は出ない）。

### 交差検証（train 側、読みでまとめた 5 分割）

| 組 | C=0.1 | C=0.3 | C=1 | C=3 |
|---|---|---|---|---|
| c1 | 0.809 | 0.813 | 0.816 | 0.806 |
| c2 | 0.811 | 0.818 | 0.809 | 0.787 |
| c3 | 0.822 | 0.829 | **0.830** | 0.823 |

- 数字は full（式と核の両方が合う割合）。参考: 規則表 0.667、E2b の level 1（品詞あり）0.819、level 3（MeCab）0.829。
- 選んだのは **c3、C=1.0**（full 0.830、register 0.859、nucleus 0.934）。特徴 3,501 個、クラス 12 個（H0〜H6、L0、L2〜L5）。
- 選び方は事前に決めたとおり（full が最大、同点は c1・c2・c3 の順、C の小さい方）。held-out は見ていない。
- 記録: `data/keihan/rules/converter_metrics.json` の `cpp_compatible`（既存の項目は残した）。重み: `data/keihan/rules/converter_cpp.json`。

### C++ の生成

- `uv run python -m keihan_tools.converter_cpp generate` が `mecari/keihan/tokyo_to_keihan_converter.cc`（約 560 KB）を書く。
- 特徴のキーはバイト列の順に並べて二分探索する。重みは double の repr。特徴の順は Python と同じ。最大のクラスは安定ソートで選ぶ。
- テストで、作り直した結果が生成物とバイト単位で同じことを確かめる（`tests/test_converter_cpp.py`）。
- API は `KeihanLabel ConvertTokyoToKeihanLearned(const ConverterInput&)`。L1 は返さない。
- 重みは Wiktionary（CC BY-SA 4.0）由来。帰属は `data/keihan/LICENSE-DATA.md`。

### 文の付け方（変換器のモード）

教師′（`silver.label_sentence` の変換器のモード）と同じ手順を C++ で行う。ただし次の 2 点が違う。

1. **辞書を引かない**。B3 の辞書は C++ に入っていないので、語ごとの京阪式の値を使わず、すべて変換器で決める。
2. **機能語の判定は表層だけ**。MeCab を使えないので、閉じたリスト（`function_words.txt`、UniDic の品詞から作った 1,043 語）に、表層ごとの上書きの表（`function_surfaces.tsv`、40 件。機能語にするもの 4、内容語にするもの 36）を当てる。
   - 表は Wikipedia 5 万文の 1 段目の出力で、句の中のトークンを文脈の中の MeCab で判定して表層ごとに数えたもの。
   - **上書きの規則（修正 1）**: 多数の側が閉じたリストと違い、かつ 0.5 に対する片側の正確な二項検定で p < 0.05 のときだけ上書きする。それ以外は閉じたリストのまま。
   - 最初の版（83 件）は「2 回以上の多数決」で、ねん（8 回中 3 回が機能語）・はっ（2 回中 0 回）・やろう（2 回中 0 回）のような根拠の弱い上書きが入っていた。関西の文末の形が内容語になり、核の位置がずれていた。
   - 変更のきっかけは、レビューで評価文の出力を見たこと（下の突き合わせの表の旧版）。そのため、規則は評価文に合わせたものではなく一般的な統計の規則とし、測り直す前に決めた。表は 1 回だけ作り直した。held-out は 1 回だけ測り直し、値はそのまま載せる。ほかの調整はしていない。
   - トークン単位で MeCab と一致する割合は、閉じたリストだけで 93.4%、表を当てて 99.64%（666,829 トークン。最初の版は 99.66%）。
   - 漢語 2 字の例外（MeCab の語種）も使わない。
3. **無音の単位は句に入れない**。`sil-s` のような句頭でない無音の単位はアクセントが無く、拍・核・読みに入れない。トークン全体が句の中かは、アクセントのある単位の数と比べる（Python と C++ で同じ）。
4. **L1 を作らない**。東京の核が内容語より後ろにある句で、内容語の拍が 0 で核が 1 拍目のときは、式を高起にする（H1。`KeepTokyoNucleusAfterContentWord`）。

拍の数え方の前提: 1 段目の東京の核（`type`）は `LengthInMora` で数え、変換器の拍は `KeihanMoraCount`（小書きの仮名を数えない）で数える。両者は単位の中で核までは同じ数になることを前提にしている（違うときは単位の拍数で頭打ち）。Python も同じ前提。

## 突き合わせ

### 語（正解の TSV）

- train の語（3,362 対）と、評価文 100 件の文の付け方で変換器に渡した入力とトークン、合わせて 3,769 行（修正 1 の前は 3,776 行。無音の単位を読みに入れなくなり、表が変わったため）。`mecari/keihan/testdata/converter_golden_words.tsv`。
- C++ のテスト（`tokyo_to_keihan_converter_test`）で全行を比べ、1 件でも違えば失敗する。**3,769/3,769 一致**。
- この TSV が今の Python の変換器と一致することも pytest で確かめる（公開モデルは要らない。`test_committed_golden_words_match_current_converter`）。

### 文

- 評価文 100 件の Python の付け方（`converter_cpp.cpp_label_sentence`）を `converter_golden_sentences.tsv` に置き、C++ のテスト（`two_stage_analyzer_test`）で比べる。**100/100 一致**。pytest でも TSV と今の Python の一致を確かめる（`test_committed_golden_sentences_match_current_python`）。
- 互換セットでも `e2_eval parity` で比べた（C++ は `mecari_analyze_main --keihan` の出力）。

修正 1 の後:

| セット | 文 | C++ = Python（同じ手順） | C++ = 教師′（MeCab、辞書なし） | 違いの内訳 |
|---|---|---|---|---|
| 評価文 | 100 | 100 | 97 | 機能語の判定 3 |
| jsut5000 | 5,000 | **5,000** | 4,890 | 機能語の判定 93、漢語 2 字の例外 17 |
| yomi300 | 300 | 300 | 300 | - |
| fresh99 | 99 | 99 | 99 | - |

修正 1 の前（最初の版）:

| セット | 文 | C++ = Python（同じ手順） | C++ = 教師′（MeCab、辞書なし） | 違いの内訳 |
|---|---|---|---|---|
| 評価文 | 100 | 100 | 90 | 機能語の判定 10 |
| jsut5000 | 5,000 | 4,999 | 4,851 | 機能語の判定 131、漢語 2 字の例外 18、移植の差 1 |
| yomi300 | 300 | 300 | 300 | - |
| fresh99 | 99 | 99 | 98 | 機能語の判定 1 |

- 最初の版の移植の差 1 件（jsut5000 の 2258 文目）は Python 側の誤りだった。`836(^はち さ!ん ^ろく!)-(の sil-s)` で、Python は無音の単位 `sil-s` を 5 拍と数えて句に入れ、`si!l-s` と単位の中に核を置いていた。修正 1 で無音の単位を句から外した（C++ と同じ）。E2b の教師のデータは付け直していない（影響は train 2 行、dev 1 行）。
- 修正 1 の後に残る教師′ との違いは、表層だけの機能語の判定（より・ない・なく・し・い が多い）と漢語 2 字の例外。評価文の 3 件はひん・やっで、閉じたリストでは機能語だが、MeCab は関西の形を内容語と切る。こちらは C++ の方が関西の形に合う。
- 最初の版の評価文の 10 件のうち 7 件は、表が少ない回数で内容語に上書きした ねん・はっ によるもの（例: しんどい+ねん が 1 つの内容語の範囲になり `しんど!い`、教師′ は `しん!どい`）。修正 1 の二項検定の規則で上書きしなくなった。

## 精度（held-out、Wiktionary の語、n=850）

公開モデル（1 段目）で語を 1 文として解析し、語の式と核を正解と比べる（`e2_eval word` / `baselines`、E2b と同じ条件）。

| 方式 | full | register | nucleus |
|---|---|---|---|
| B0（公開モデル + 規則表） | 0.635 | 0.765 | 0.793 |
| B0′（公開モデル + E2b の変換器、MeCab の特徴） | 0.765 | 0.815 | 0.885 |
| B0′ の変換器を C++ 互換の変換器に替えたもの（Python） | 0.761 | 0.816 | 0.884 |
| 教師′（変換器のモード） | 0.754 | 0.818 | 0.869 |
| **C++ の変換器のモード（`--keihan`、新しい既定）** | **0.755** | 0.809 | 0.885 |
| 同、修正 1 の後（1 回だけ測り直し） | **0.755** | 0.809 | 0.885 |
| 2 段構成（e2b_fix1_full_keep、予備は変換器） | 0.742 | 0.829 | 0.852 |
| `--keihan_mode=rules`（C++） | 0.635 | 0.755 | 0.802 |

- 修正 1（無音の単位、機能語の表）の後も 850 語の出力は 1 語も変わらなかった（held-out の語は 1 語の文で、句の中の機能語や無音がほとんど出ないため）。
- C++ の変換器のモードは B0 より 0.120 高く、B0′ より 0.009 低い（850 語のうち 8 語。丸めた値どうしの差では 0.010）。2 段構成より 0.013 高い。
- B0′（C++ 互換の変換器、0.761）との差の 38 語はすべて、1 段目が複数のトークンに分けた語。文の手順では内容語の範囲をまとめて変換し、漢語 2 字の例外が無い。38 語のうち C++ だけが正しい 10、B0′ だけが正しい 15、両方誤り 13。
- 2 段構成の予備: held-out の語で 1 語（ほかに複数の句になった語 6）。
- 規則モードは B0 と full が同じ（register・nucleus の小さな差は、複数のトークンの語を文の手順で扱うため）。

## 構造の検査（評価文 100 件）

| 方式 | 句 | 低起の句 | L1 | 句の中の式の食い違い | 高低列の不一致 | 予備 |
|---|---|---|---|---|---|---|
| 変換器のモード | 318 | 76 | 0 | 0 | 0 | 0 |
| 規則モード | 318 | 75 | 0 | 0 | 0 | 0 |
| 2 段構成 | 320 | 72 | 0 | 0 | 0 | 0 |

## 速度

jsut5000（5,000 文）を `--output_format=mcorpus` で 3 回ずつ解析した（24 スレッドの機械、`/usr/bin/time`）。1 文だけの解析は起動とモデルの読み込みの時間。

| 方式 | 5,000 文の実時間 | CPU 時間 / 文 | 1 文だけの実時間 |
|---|---|---|---|
| 東京式 | 1.19 秒 | 3.9 ms | 0.27 秒 |
| 変換器のモード | 1.31 秒 | 4.3 ms | 0.28 秒 |
| 規則モード | 1.39 秒 | 4.6 ms | 0.29 秒 |
| 2 段構成 | 2.94 秒 | 9.6 ms | 0.82 秒 |

- 変換器のモードは東京式より CPU 時間で約 9% 増え、2 段構成の半分以下。2 段目のモデル（51 MB）の読み込みも要らない。

## 2 段構成の予備率（予備が変換器になった後）

| セット | 文 | 予備 |
|---|---|---|
| 評価文 | 100 | 0 |
| jsut5000 | 5,000 | 6 |
| yomi300 | 300 | 0 |
| fresh99 | 99 | 3 |

合計 9/5,399（0.17%）で E2b と同じ（予備の判定は変えていない）。

## 限界

- 辞書を引かないので、B3 の辞書にある語でも変換器の値になる。
- 機能語の判定は表層だけ。表は Wikipedia の文で数えたので、関西の形は閉じたリストの判定のまま（修正 1 で根拠の弱い上書きは外した）。jsut5000 では 93 文で文脈の中の MeCab と判定が違う。
- 漢語 2 字の例外が無い（jsut5000 で 17 文に差）。
- 東京の核が内容語の 7 拍目以降にあると、その位置は保たれない（クラスは H6 まで、`acc` は 6 で頭打ち）。
- held-out の full は B0′（MeCab の特徴）より 0.009 低い（8 語）。品詞を使えないことの代価。
- 正解は Wiktionary の語だけで、文の京阪式の正しさは測っていない（評価文は構造の検査だけ）。

## 再現

```
cd tools/keihan/py
uv run python -m keihan_tools.converter fit-cpp --out ../../../data/keihan/rules/converter_cpp.json --metrics ../../../data/keihan/rules/converter_metrics.json
uv run python -m keihan_tools.converter_cpp generate
uv run python -m keihan_tools.converter_cpp golden --model <公開モデル>
uv run python -m keihan_tools.e2_eval word --model <公開モデル> --keihan-mode converter --bin-dir <バイナリ>
uv run python -m keihan_tools.e2_eval struct --model <公開モデル> --keihan-mode converter --bin-dir <バイナリ>
uv run python -m keihan_tools.e2_eval baselines --model <公開モデル> --bin-dir <参照バイナリ> --dic <B3 の辞書> \
  --converter ../../../data/keihan/rules/converter.json --converter-cpp ../../../data/keihan/rules/converter_cpp.json
uv run python -m keihan_tools.e2_eval parity --stage1 <1 段目の mcorpus> --cpp <--keihan の mcorpus>
```
