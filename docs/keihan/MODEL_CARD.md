# モデルカード: Mecari 京阪式（関西）アクセント

このカードは、フォーク [ayutaz/mecari](https://github.com/ayutaz/mecari)（[google/mecari](https://github.com/google/mecari) のフォーク）の京阪式アクセントの解析について、用途・データ・評価・限界・ライセンスをまとめたものです。
数字はすべてリポジトリの記録（下の各節に書いたファイル）から写しています。
`tools/keihan/py/tests/test_model_card.py` が、件数・正解率・閾値などの数字を、コミットした記録から計算し直して、このカードと突き合わせます。
記録の一部（学習のエポック、学習データの sha256）は、作業ディレクトリの学習の出力から `data/keihan/eval/heldout_word_metrics.json` と manifest に写したものです。

**最初に知っておいてほしいこと**: 京阪式の正しさを人が確かめたことは一度もありません（人による確認なし）。精度の数字は、Wiktionary の京阪式アクセントの記述を正解とした「単語を 1 語ずつ入れたとき」のものだけです。文の中での正しさを測る正解データはありません。

## 1. 何をするものか

- 日本語の文を入れると、読み（発音）・アクセント句の区切り・句の式（高起 / 低起）・核（下がり目）の位置を、京阪式（大阪・京都の型）で出します。
- 想定する用途は **音声合成（TTS）のフロントエンド** です。LTSV の出力に `low_onset`（句の式）と `pitch`（拍ごとの H/L）が付きます。高低の規則は [`pitch-pattern.md`](pitch-pattern.md)。
- 想定しない用途:
  - 方言学の資料や、京阪式アクセントの「正解」としての利用（人が確かめていないため）。
  - 東京式の解析の代わり（京阪式のフラグを付けなければ、出力は本家と同じ東京式です）。
  - 京阪式の中の地域差（大阪と京都、世代差）を区別すること。モデルは区別しません。

## 2. 3 つのモード

分割と読みは、どのモードでも 1 段目の **本家の公開モデル（東京式、`mecari_prons_pitch.bin`）** が決めます。京阪式のアクセントの付け方だけがモードで違います。

| モード | 指定 | 中身 | 追加のファイル |
|---|---|---|---|
| **converter（既定）** | `--keihan` か `--keihan_mode=converter` | 1 段目の東京式の核を、学習した東京式 → 京阪式の変換器（多項ロジスティック回帰）で京阪式に直す。変換器は C++ に組み込み済み（`mecari/keihan/tokyo_to_keihan_converter.cc`） | 無し |
| two_stage（任意） | `--keihan_accent_model=<京阪モデル>` | 京阪式のアクセントだけを予測する 2 段目のモデル（`keihan_e2b_fix1_full_keep.model`）。2 段目の出力が使えない文は、その文だけ converter に落ちる | 京阪モデル（GitHub Release の資産。git には入れない） |
| rules（比較用） | `--keihan_mode=rules` | 以前の規則表（B2、拍数区分 × 東京の型の多数決） | 無し |

- 既定を converter にしたのは、事前に決めた判定（2 段目のモデルが「銀ラベルの付け器」から 0.01 以上劣れば変換器だけのモードを既定にする）に当たったためです（[`training.md`](training.md) の「E2b 修正 1」）。
- 使い方とフラグの組み合わせは [`converter.md`](converter.md)。Python からは [`python/mecari_keihan`](../../python/mecari_keihan/README.md)、ブラウザではウェブデモの 京阪式 の切り替え（converter のみ）。

### 動かすのに要るもの

- **このフォークでビルドした `mecari_analyze_main`**。京阪式のフラグは本家のバイナリにはありません。
  - two_stage の京阪モデルは、辞書に京阪式の値（96 以上の値）を持ちます。A4 より前のバイナリ（本家を含む）で読むと、その値は `Lexical accent out of range` の WARNING を出して捨てられます（東京式の値は残るので動きますが、京阪式にはなりません）。京阪モデルは、このフォークの A4 以降のバイナリと組で使ってください。
- 本家の公開モデル `mecari_prons_pitch.bin`（[google/mecari の Releases](https://github.com/google/mecari/releases)）。converter・two_stage・rules のすべてで 1 段目に使います。

## 3. 1 段目: 本家の公開モデル

- 本家の README の「Models」の節は、次のように書いています: *"Trained models can be found in Releases. The training data for these models is not open-source but the trained models are available under the Apache 2 license. All models target Tokyo Standard Japanese (標準語)."*
- つまり公開モデルは **Apache License 2.0** で、学習データは公開されていません。このフォークは公開モデルを改変も再配布もせず、利用者が本家の Releases から取ってくる前提です。
- 公開モデルは次の 2 か所で使いました。
  - 既定の converter モードの実行時の 1 段目。
  - two_stage の京阪モデルの学習データ作り。学習文の分割・読み・東京式の核は、公開モデルの出力です。

## 4. データ

### 4.1 京阪式アクセントの記述: Wiktionary（正解と変換器の元）

- 日本語版ウィクショナリーのダンプ `jawiktionary-latest-pages-articles.xml.bz2`（2026-12-01）から、テンプレート `{{ja-accent-common|region=京阪|...}}` の上野式ラベル（H0、H1、L0、L2 など）を機械的に抽出しました。
  - 結果: 7,574 項目（`data/keihan/wiktionary/keihan_entries.tsv`）。
  - 東京式の核と対になる 4,212 対（`pairs.tsv`）。
- 対は読みの単位で train 3,362 対と held-out 850 対に分けました（`split.tsv`）。held-out は評価だけに使います。
- この train 側の 3,362 対から、次のものを作りました。
  - B2 の規則表（`data/keihan/rules/tokyo_to_keihan.tsv`、C++ の `tokyo_to_keihan_rules.cc`）
  - Python の変換器（`converter.json`）
  - C++ の変換器（`converter_cpp.json`、`tokyo_to_keihan_converter.cc`）
- 変換器の設定は train 側の交差検証（読みでまとめた 5 分割、seed 20261216）だけで選び、held-out は使っていません。

### 4.2 学習文（two_stage の京阪モデル）

two_stage の京阪モデルは、次の文で学習しました。記録は `data/keihan/train/e2b_fix1_manifest.json` です（文の本文は含まず、件数と sha256 だけ）。
ラベルはすべて機械的に付けた「銀ラベル」です。付け方は次のとおりです。

1. 公開モデルの出力（東京式）を読む。
2. Wiktionary の train 側の辞書値を優先して使う。
3. 辞書値の無い語は、変換器で京阪式に直す。

人が確かめたラベルは 1 つもありません。

| 出典 | 件数 | train | dev | ライセンス |
|---|---|---|---|---|
| Wikipedia 日本語版の文（銀コーパス） | 50,000 | 49,088 | 912 | CC BY-SA |
| Codex が書いた大阪弁の文 | 5,212 | 5,130 | 82 | 下記 |
| CPJD の大阪弁話者の文 | 250 | 244 | 6 | CC BY-SA 4.0 |
| 合計 | 55,462 | 54,462 | 1,000 | |
| Claude が書いた文 | 0 | 0 | 0 | |

- **Wikipedia**:
  - Hugging Face のデータセット `wikimedia/wikipedia` の `20231101.ja`（シャード `ja-00000.parquet`）から 50,000 文を抽出しました（`tools/keihan/py/scripts/extract_wiki_sentences.py`）。
  - 文の本文はリポジトリにも Release にも入れず、再配布しません。
  - Wikipedia の文章は CC BY-SA で提供されています（帰属: Wikipedia 日本語版の執筆者）。
  - 学習データの manifest の `licenses.wikipedia` は `CC BY-SA 4.0 (Wikipedia)` と書いてありますが、正確には「CC BY-SA（古い版は 3.0、新しい版は 4.0）」です。manifest は学習時の記録なので書き換えず、ここで注記します。
- **Codex**: 生成元ごとの内訳は次の 4.3。
- **CPJD**:
  - CPJD: Crowdsourced Parallel Speech Corpus of Japanese Dialects（ver.1、テキストのみ。高道 慎之介・猿渡 洋、東京大学。CC BY-SA 4.0）。
  - コーパスのページ: https://sites.google.com/site/shinnosuketakamichi/research-topics/cpjd_corpus
  - 文献: Shinnosuke Takamichi and Hiroshi Saruwatari, "CPJD Corpus: Crowdsourced Parallel Speech Corpus of Japanese Dialects", LREC 2018（ACL Anthology L18-1067、https://aclanthology.org/L18-1067/）。
  - 使ったのは大阪弁話者（M003）の 250 文です。
- **評価文との重なりの除外**: 評価文 100 件と 10 字以上の部分文字列を共有する文、または 10 字未満の評価文をまるごと含む文は除く規則です。該当は 0 件でした。重複も 0 件でした。
- **学習データのファイル**（リポジトリの外。sha256 は manifest と同じ）:
  - `train.mcorpus`（54,462 行）: `0b251d2004d6ea19ae4413d72ac79a5125b0c3763fc142cb2e848f1718d42acb`
  - `dev.mcorpus`（1,000 行）: `5cb34a030036d2a4fa2c745557573ce169c475974e8a15ea2de73a73ad5bacc2`
  - `train_step2.mcorpus`（10,000 行、train の部分集合。このモデルの学習には使っていない）: `e20161069948cf73fc042d3de69d45b8cc62a54c14dbd2c88a22cb0b4062b92a`

### 4.3 生成元ごとの件数（生成した文）

| 生成元 | 学習に使った件数 | 内訳 |
|---|---|---|
| Codex（Codex CLI 0.173.0、モデル gpt-6.1-sol、推論 medium） | 5,212 | Wikipedia の文の大阪弁への書き換え 3,687、CPJD の標準語の文（common_set1）の書き換え 240、自由作文 1,285 |
| gpt-oss-120b | 0 | 試作だけ。関門で不合格 |
| Qwen3-Swallow-32B-RL-v0.2 | 0 | 試作だけ。関門で不合格 |
| Gemma 4（gemma-4-31B-it） | 0 | 試作だけ。関門で不合格 |
| Claude | 0 | 学習データは 1 文も書いていない（下記） |

- **オープンモデルの出力は学習に使っていません。**
  - 3 つのオープンモデルは、試作（各 10 文）で、事前に決めた機械的な関門に落ちました。
  - 関門の値: 書き換えの写し率 30% 以下、関西弁の標識（文末の や・ねん・やん、否定の へん・ひん、はる）を含む率 70% 以上、行数の食い違い 0。
  - 結果: 標識率は Codex 70%、gpt-oss-120b 60%、Qwen3-Swallow 40%、Gemma 4 60%。合格は Codex だけです。
  - 閾値は結果を見た後に変えていません。
  - 記録は `data/keihan/gen/gate.json` と `data/keihan/gen/mass_manifest.json` です（どちらも文を含まない）。試作の文と指示文は `data/keihan/gen/pilot/`、Codex の規則表は `data/keihan/gen/rules/` にあります。
  - オープンモデルの試作の出力は、確認ページ用の項目（`tools/keihan/review/c2_review_items.jsonl`）に残っているだけです。ただし確認は行われず、学習にも使っていません。
- Codex の 5,212 文は Codex の出力そのものです。選別は規則だけで行い、次の文を除きました: 写し 227、英字 3、説明文の混入 42、禁止語 1、評価文との一致 3、評価文との 10 字以上の部分一致 4、重複 108。
  - Wikipedia から書き換えた 3,687 文は、作業ディレクトリにだけ置いています。
  - CPJD の書き換えと自由作文の 1,525 文は、`data/keihan/gen/codex.jsonl` にあります。Wikipedia から書き換えた 3,687 文は、文を含まない索引（`input_id` と入力・出力の SHA-256）だけを `data/keihan/gen/codex_wiki_index.json` に置いています。
- **生成器は Codex の 1 つだけ** です（限界の節を参照）。
- **Claude の役割**:
  - コードとドキュメントを書きました。
  - 評価専用の文 100 件（`data/keihan/eval/claude_eval_sentences.jsonl`、各行 `train_forbidden: true`）を書きました。
  - 学習データは書いていません。manifest の `claude_records` は 0 です。

### 4.4 UniDic

UniDic は、次の 4 か所で使いました。

| どこで | 何を | 版とライセンス |
|---|---|---|
| two_stage の京阪モデルの辞書 | 見出し・品詞・東京式の核。本家の `import_unidic_main` で 867,017 行の辞書にした | unidic-cwj-3.1.1。BSD-3-Clause / GPL / LGPL の三つから **BSD-3-Clause** を選択 |
| 機能語の閉じたリスト（`data/keihan/rules/function_words.txt`、1,043 語。C++ の変換器に埋め込み） | 助詞・助動詞の項目を持つ平仮名の表層 | 同上 |
| 銀ラベルの付け器 | 漢字 2 字の語の語種（goshu）、文脈の中の助詞・助動詞の判定（MeCab） | unidic-lite 1.0.8（UniDic 2.1.2、BSD-3-Clause） |
| Python の変換器（`converter.json`）の特徴 | 表層の解析（語種・品詞・ノード数） | 同上 |

### 4.5 使っていないもの

- **JMD**: 使っていません。学習・変換器・評価のどこにも入っていません。
  - JMD は非商用のライセンスのため、E2 の学習データを決めたときに除外しました。
  - 学習データを組み立てる `keihan_tools.e2_data` は、出典 `jmd` を受け付けません。
- NHK などの市販のアクセント辞典、Llama 系・PLaMo・旧 Gemma（1〜3）・xAI の出力: 使っていません。
- オープンモデルの出力: 学習には使っていません（上記）。

## 5. 評価

### 5.1 語単位（Wiktionary の held-out、n=850）

**定義**:

- Wiktionary の held-out 側の 850 対を、1 語を 1 行 1 文として解析します。
- 最初のアクセント句の式（高起/低起）と核の位置を、Wiktionary の上野式ラベルと比べます。
  - **full**: 式と核の両方が一致した割合。
  - **register**: 式だけが一致した割合。
  - **nucleus**: 核の位置（0 は核なし）だけが一致した割合。
- 1 語が 2 句以上に分かれたときは、最初の句で採点します。
- 正解は Wiktionary の記述だけです。人が確かめた値ではありません。

数字の記録は `data/keihan/eval/heldout_word_metrics.json`（元は `keihan_tools.e2_eval word` / `baselines` の出力）です。

| 方式 | full | register | nucleus |
|---|---|---|---|
| B0（公開モデル + 規則表） | 0.635 | 0.765 | 0.793 |
| B0′（公開モデル + Python の変換器、品詞と MeCab の特徴あり） | 0.765 | 0.815 | 0.885 |
| B0′ の変換器を C++ 互換の変換器に替えたもの（Python） | 0.761 | 0.816 | 0.884 |
| 教師′（銀ラベルの付け器、変換器のモード） | 0.754 | 0.818 | 0.869 |
| **converter モード（既定、--keihan）** | **0.755** | 0.809 | 0.885 |
| two_stage モード（keihan_e2b_fix1_full_keep.model、予備は変換器） | 0.742 | 0.829 | 0.852 |
| rules モード（B2 の規則表、比較用） | 0.635 | 0.755 | 0.802 |

- 既定の converter モードは B0 より 0.120 高く、B0′ より 0.009 低い値です（850 語のうち 8 語。丸めた値どうしの差では 0.010）。差は、品詞を使えないことの代価です。
- two_stage は、語単位では converter より 0.013 低い値です。文の中の句のまとまりや助詞との結び付きは two_stage の方が扱えるはずですが、それを測る正解データはありません。
- held-out は設定の選択には使っていません。例外は 2 つで、どちらもそれぞれ 1 回だけ測りました。
  - E2 / E2b で学習したモデルから最良を選んだとき。
  - 事前に決めた既定の判定。
- two_stage と rules は E2c で 1 回だけ測りました。E2c 修正 1 の後は converter だけを測り直し、850 語の出力は 1 語も変わりませんでした。
- E4 で、Release の候補としてビルドしたバイナリで converter と two_stage を測り直しました。850 語の出力は、上の記録と 1 語も変わりませんでした（設定の選択には使っていません）。

### 5.2 変換器の交差検証（Wiktionary の train 側 3,362 対、読みでまとめた 5 分割）

記録は `data/keihan/rules/converter_metrics.json` です。

| 設定 | CV full | CV register | CV nucleus |
|---|---|---|---|
| 規則表（B2、同じ分割） | 0.667 | 0.785 | 0.807 |
| Python の変換器 level 3、C=0.3（品詞と MeCab の特徴あり） | 0.829 | 0.855 | 0.935 |
| **c3、C=1.0（採用。C++ の変換器、品詞なし）** | **0.830** | 0.859 | 0.934 |

### 5.3 文単位

- **文単位の精度は N/A** です。文の京阪式を人が確かめた正解データはありません（人による確認をしない方針のため）。
- 代わりに、評価文 100 件（Claude が書いた大阪弁の口語の文。評価専用で、学習には一度も使っていない）で構造の検査だけをしました。
  - L1（低起の句の 1 拍目に核）は京阪式に無い型です。
  - 「句の中の式の食い違い」は、1 つの句の中で式が揃わないことです。
  - 「高低列の不一致」は、LTSV の `pitch` と mcorpus から計算した高低の食い違いです。

| モード | 句 | 低起の句 | L1 | 句の中の式の食い違い | 高低列の不一致 | 予備 |
|---|---|---|---|---|---|---|
| converter | 318 | 76 | 0 | 0 | 0 | 0 |
| two_stage | 320 | 72 | 0 | 0 | 0 | 0 |
| rules | 318 | 75 | 0 | 0 | 0 | 0 |

- これは「形として京阪式の規則を破っていない」ことの検査で、高低が正しいかどうかは測っていません。
- 東京式の出力（フラグなし）は本家と同じです。互換セット（jsut5000・yomi300・fresh99）で、差分 0 を確かめました（[`compat.md`](compat.md)）。

## 6. two_stage の京阪モデル

| 項目 | 値 |
|---|---|
| ファイル | `keihan_e2b_fix1_full_keep.model`（51,374,112 バイト） |
| sha256 | `d488f9947017d760ff31867cba91e3a55b0e20d680ca0ca3b85673ae8fb685f6` |
| 学習データ | 上の 4.2 の train 54,462 文（dev 1,000 文） |
| 辞書 | `dic_keihan_model_keep.ltsv`（UniDic 由来の 867,017 行に京阪式の値を付けたもの、全行 keep） |
| 学習 | `--ja_accent_system=keihan --pron_type=prons --output_model_type=linear`、AROW-FOBOS r=1.0 c=0.01、dev の正解率が最良のエポック 8（0.925） |
| 置き場所 | GitHub Release の資産（git には入れない） |

- 辞書の京阪式の値には 2 種類あります。
  - Wiktionary 由来: 5,115 行（held-out の読みには付けない）。
  - 規則由来: 360,994 行。これを変換器の値に書き換えました（`keihan_src:model`）。
- モデルには、学習時の辞書と、学習用の資源（数詞の接尾辞・金額・時刻の表、外国語 → かなのモデル）が入っています。資源の出典とライセンスは 8.3。

## 7. 限界

- **人による確認が無い**: 学習ラベル・変換器・評価の正解のどれも、人が確かめていません。ユーザーも評価しない方針です。
- **正解は Wiktionary だけ**: 正解は Wiktionary の記述だけです（1 つの資料）。その記述の偏りや誤りは、そのまま変換器と評価に入ります。また、評価は単語を 1 語ずつ入れたときの精度だけです。
- **生成器が 1 つ**: 大阪弁の学習文は、ほぼすべて（5,212 / 5,462）が Codex の出力です。
  - 単一のモデルの癖がそのまま入っています。
  - 書き換えの元の 94% は Wikipedia（百科事典の文体）です。
  - 実在の話者の文は CPJD の 250 文だけです。
- **量産した文の関西弁らしさは関門より低い**: 量産した 5,212 文のうち、関西弁の標識（文末の や・ねん・やん、否定の へん・ひん、はる）を含む文は 3,077 / 5,212（59%）です。試作の関門の基準（70% 以上）を下回ります。
  - 関門は試作（各 10 文）で生成元を選ぶためのもので、量産した文には標識の率の下限を設けていません。
  - 標識の無い文が、標準語に近い文として学習に入っています。
- **銀ラベル**: two_stage の学習ラベルは、規則・変換器・Wiktionary の辞書値から機械的に作ったものです。モデルはその付け方を真似るので、付け器を大きく超えることはありません（語単位で教師′ 0.754 に対しモデル 0.742）。
- **既知の誤り**:
  - 「雨」は、3 つのモードとも `^あ!め`（H1、高低 HL）になります。京都・大阪の「雨」は低起（L2、LH）とされることが多い語です。原因は、東京式の頭高 2 拍からの変換です。
  - 評価への合わせ込みを避けるため、個別には直していません。
  - 「雨」は Wiktionary の京阪式の項目に無いので、held-out の数字には入っていません。
- **7 拍目以降の核は出ない**: 変換器のクラスは H6 まで、東京式の核の特徴は 6 で頭打ちです。そのため、内容語の 7 拍目以降の核は出ません。
- **1 段目に品詞が無い**: 公開モデルの出力には品詞がありません。そのため C++ の変換器は品詞も MeCab も使いません（Python の変換器 B0′ より語単位で 0.009 低い）。
  - 句の中の助詞・助動詞の判定は表層だけで行います（UniDic の閉じたリストと、40 件の上書きの表）。
  - 関西の形（ひん・やっ など）は、閉じたリストの判定のままです。
  - 漢語 2 字の例外（語種）も使いません。
- **converter モードは辞書を引かない**: Wiktionary に載っている語でも、変換器の値になります。
- **複数行の入力（ウェブデモ）**: ウェブデモは入力全体を 1 つのラティスで解析します（本家の東京式と同じ）。CLI は 1 行を 1 文として解析します。
  - そのため、複数行をまとめて入れると、デモと CLI で高低が違うことがあります。
  - E3 の確認では、fresh99 の文を複数まとめて 1 つの入力にしたときに違いが出ました（1 文ずつなら一致）。この確認の記録はコミットしていません。
  - Python の `mecari_keihan` は CLI と同じく 1 行を 1 文として扱います。
- **地域差・世代差**: 「京阪式」を 1 つの体系として扱い、大阪と京都の違い、新しい世代の変化は区別しません。

## 8. ライセンスと帰属

### 8.1 区分

| もの | ライセンス |
|---|---|
| コード（C++、Python、TypeScript、スクリプト） | Apache License 2.0（`LICENSE`。本家と同じ） |
| 京阪モデル `keihan_e2b_fix1_full_keep.model`（Release の資産） | **CC BY-SA 4.0**。埋め込まれた第三者の資源は 8.3 の通知に従う |
| `data/keihan/` のデータ | 主に CC BY-SA 4.0。ファイルごとの区分は [`data/keihan/LICENSE-DATA.md`](../../data/keihan/LICENSE-DATA.md) |
| C++ に埋め込んだデータ（変換器の重み、B2 の規則表） | CC BY-SA 4.0（Wiktionary 由来）。それを含むファイルのコードの部分は Apache License 2.0 |
| ビルドしたバイナリ（`mecari_analyze_main`、ウェブデモの WASM） | コードは Apache License 2.0。埋め込みの Wiktionary 由来のデータは CC BY-SA 4.0 の条件で頒布される（`NOTICE`） |

- 京阪モデルを CC BY-SA 4.0 にする理由:
  - 継承（ShareAlike）の条件のある資料から作ったためです。
  - 該当する資料は、Wiktionary 由来の辞書値と銀ラベル、CPJD の文、Wikipedia の文とその書き換えです。
  - 再配布や改変したモデルの配布は、同じ CC BY-SA 4.0 で行い、下の帰属を残してください。
- 学習したモデルが学習文の「翻案」に当たるかには議論があります。ここでは保守的に、継承の条件に従う扱いにしています。
  - Wikipedia の古い版の文章は CC BY-SA 3.0 です。CC BY-SA 3.0 の翻案は 4.0 で提供できるので、食い違いはありません。

### 8.2 帰属

- **Wiktionary**: 日本語版ウィクショナリーの編集者（ja.wiktionary contributors）、https://ja.wiktionary.org/ 、CC BY-SA 4.0。
  - 京阪式アクセントの記述を抽出・分割し、規則表・変換器の重み・辞書値・銀ラベルを作りました。
- **Wikipedia**: Wikipedia 日本語版の執筆者、`wikimedia/wikipedia` 20231101.ja、CC BY-SA。
  - 銀コーパスの 50,000 文と、Codex の書き換えの元の文です。本文は再配布しません。
- **CPJD**: CPJD: Crowdsourced Parallel Speech Corpus of Japanese Dialects ver.1（高道 慎之介・猿渡 洋、東京大学）、CC BY-SA 4.0。
  - https://sites.google.com/site/shinnosuketakamichi/research-topics/cpjd_corpus
  - Takamichi and Saruwatari, LREC 2018（ACL Anthology L18-1067）。
  - 大阪弁話者の 250 文を学習に、標準語の文（common_set1）を Codex の書き換えの元に使いました。
- **UniDic**: Copyright (c) 2011-2021, The UniDic Consortium; Copyright (c) 2022, Teruaki Oka。**BSD-3-Clause** を選択。全文は `data/keihan/LICENSE-DATA.md`。
- **Mecari**: Copyright 2026 Google LLC、**Apache License 2.0**。
  - 本家のコードと公開モデル（`mecari_prons_pitch.bin`）が対象です。このフォークの変更は "The Mecari Keihan fork contributors" による（`NOTICE`）。
- **Codex の出力**: 学習に使った 5,212 文は、フォークの作者が OpenAI の利用規約の下で生成しました（Codex CLI 0.173.0、gpt-6.1-sol、推論 medium、2026-12-15）。
- **オープンモデル**（gpt-oss-120b、Qwen3-Swallow-32B-RL-v0.2、Gemma 4）: 試作の出力だけで、学習には使っていません。

### 8.3 京阪モデルに入っている第三者の資源

学習は本家の手順で行いました。そのため、モデルには学習時の辞書と資源が入っています。

| 資源 | 出典 | ライセンス |
|---|---|---|
| 辞書（`dic_keihan_model_keep.ltsv`） | UniDic unidic-cwj-3.1.1 + Wiktionary 由来の値 + 変換器の値 | UniDic は BSD-3-Clause、京阪式の値は CC BY-SA 4.0 |
| 数詞の接尾辞の表（`suffix_mozc.bin`） | 本家の道具で UniDic と Mozc のオープンソース辞書から作成 | UniDic は BSD-3-Clause。Mozc の辞書は BSD-3-Clause（Google）で、IPAdic（NAIST）の表示と沖縄辞書（パブリックドメイン）を含む |
| 金額・時刻の表、外国語 → かなのモデル | 本家のリポジトリ・Releases | Apache License 2.0 |

- Release では、これらの著作権表示と許諾文を、モデルと同じ場所に置いた通知のファイルに入れます。
- いずれも許諾型のライセンスなので、CC BY-SA 4.0 のモデルに含めても食い違いはありません。

## 9. 再現の手順（スクリプトはこのブランチにすべてある。データは同梱しない）

道具はすべてこのブランチにあります（`tools/keihan/py` の `keihan_tools`、`tools/keihan/*.sh`）。
コマンドは `tools/keihan/py` で `uv run` します（依存の版は `tools/keihan/py/uv.lock` で固定）。
C++ のビルドは `tools/keihan/bazel.sh`（clang と libc++ の場所は環境変数 `MECARI_BUILD_ROOT`。`tools/keihan/py/README.md` の「開発用のスクリプト」）。

### リポジトリの外に要るもの

次は同梱していません。手順の該当する段で、手元に用意して渡します。

| もの | 入手先 | 使う段 |
|---|---|---|
| jawiktionary のダンプ（`jawiktionary-latest-pages-articles.xml.bz2`、使ったのは 2026-12-01 の版） | https://dumps.wikimedia.org/jawiktionary/ | 1 |
| UniDic cwj 3.1.1 と、本家の `import_unidic_main` で作った `dic.ltsv`（867,017 行） | UniDic の配布元、本家の `mecari/importers` | 4、4′ |
| 1 段目の公開モデル `mecari_prons_pitch.bin`（環境変数 `KEIHAN_PUBLIC_MODEL`） | 本家の Releases | 3′、5、7、9 |
| Wikipedia 日本語版の 50,000 文（`wiki_50k.txt`。Hugging Face の `wikimedia/wikipedia` の `20231101.ja` から `scripts/extract_wiki_sentences.py` で抽出） | https://huggingface.co/datasets/wikimedia/wikipedia | 5、6 |
| CPJD のテキスト（`cpjd_text-only_ver1`。大阪弁話者 M003 の `transcript.txt` と標準語の `common_set1`） | https://ss-takashi.sakura.ne.jp/corpus/cpjd/cpjd_text-only_ver1.zip | 6、7 |
| Codex による Wikipedia の文の書き換え 3,687 文（`codex_wiki.jsonl`） | 作り直すしかない（6）。索引 `data/keihan/gen/codex_wiki_index.json` で入力の文と出力を SHA-256 で照合できる | 7 |
| Codex CLI（Windows 側）と vast.ai の API キー（`VAST_API_KEY` か `KEIHAN_DOTENV`） | OpenAI、vast.ai | 6、8 |

- リポジトリにある CPJD の文は、指示文の見本（`data/keihan/gen/pilot/prompts/`）と、`data/keihan/gen/codex.jsonl` の `meta.input`（書き換えの元の標準語の文 240 文）だけです。
- Codex とオープンモデルの出力は毎回変わります。そのため 6 は同じ文を再現しません。学習に使った 5,212 文は、`data/keihan/gen/codex.jsonl` の 1,525 文と、作業ディレクトリの `codex_wiki.jsonl` の 3,687 文です。

### 手順

1. **Wiktionary の抽出**: `python -m keihan_tools.wiktionary <jawiktionary ダンプ> ../../../data/keihan/wiktionary`
2. **規則表（B2）**: `python -m keihan_tools.rules ../../../data/keihan`
3. **変換器**:
   - Python 用: `python -m keihan_tools.converter fit --out ../../../data/keihan/rules/converter.json --metrics ../../../data/keihan/rules/converter_metrics.json`
   - C++ 用: `python -m keihan_tools.converter fit-cpp --out ../../../data/keihan/rules/converter_cpp.json --metrics ../../../data/keihan/rules/converter_metrics.json`
   - 機能語のリスト: `python -m keihan_tools.function_words --dic <UniDic の dic.ltsv>`（`data/keihan/rules/function_words.txt` を作り直す。コミットした 1,043 語とバイト単位で同じになることをテストで確かめている）
   - 機能語の表層の表: `python -m keihan_tools.converter_cpp function-table --input <1 段目の mcorpus を持つ jsonl>`（Wikipedia の文が要る）
   - C++ の生成: `python -m keihan_tools.converter_cpp generate`（`mecari/keihan/tokyo_to_keihan_converter.cc`）
   - 3′ 突き合わせの正解: `python -m keihan_tools.converter_cpp golden --model <公開モデル>`（`mecari/keihan/testdata/`）
4. **辞書**: 本家の `import_unidic_main` で UniDic から `dic.ltsv` を作ります。続けて次を実行します。
   - B3: `python -m keihan_tools.lexicon ../../../data/keihan <dic.ltsv> <dic_keihan.ltsv>`
   - 4′ 変換器の値への書き換え: `python -m keihan_tools.converter rewrite-dic --dic <dic_keihan.ltsv> --converter ../../../data/keihan/rules/converter.json --out <dic_keihan_model.ltsv>`
   - 全行に `keep:true` を付けます: `awk '{print $0"\tkeep:true"}' dic_keihan_model.ltsv > dic_keihan_model_keep.ltsv`
5. **銀コーパス**: Wikipedia の文を `scripts/extract_wiki_sentences.py` で取り出し、`python -m keihan_tools.silver --input <1 行 1 文> --dic <dic_keihan.ltsv> --out <dir>`
6. **生成文**（`keihan_tools.gen`。手順の詳細と環境変数は `data/keihan/gen/README.md`）:
   - 試作と関門: `python -m keihan_tools.gen.run_c2 codex-rules`、`codex-pilot`、`open ...`、`python -m keihan_tools.gen.run_mass gate`
     （`gate` はコミットした `data/keihan/gen/pilot/` から `data/keihan/gen/gate.json` を作り直す。外のデータは要らない）
   - 量産: `python -m keihan_tools.gen.run_mass plan`、`codex`、`build`（CPJD・Wikipedia の文・Codex CLI が要る）
7. **学習データの組み立て**: `python -m keihan_tools.e2_data --input <silver の jsonl> --input ../../../data/keihan/gen/codex.jsonl --input <codex_wiki.jsonl> --cpjd-transcript <M003 の transcript.txt> --eval-jsonl ../../../data/keihan/eval/claude_eval_sentences.jsonl --build-goshu <goshu.tsv> --converter ../../../data/keihan/rules/converter.json --out <dir>`（E2 の形に、E2b から `--converter` を足したもの。training.md の「作り方」）
   - 件数と sha256 は `data/keihan/train/e2b_fix1_manifest.json` と照合できます。
8. **学習**: `tools/keihan/train_keihan.sh <out> <configs.json> <data>...`（vast.ai の CPU 機。費用の台帳は `KEIHAN_VAST_LEDGER`）
9. **評価**: `python -m keihan_tools.e2_eval word|struct|baselines ...`
   - コマンドの全体は `data/keihan/eval/heldout_word_metrics.json` の `commands`。

各手順の詳細は [`training.md`](training.md)、[`converter.md`](converter.md)、`tools/keihan/py/README.md`。

## English summary

- **What**: Keihan-type (Kansai) pitch-accent analysis for the Mecari fork [ayutaz/mecari](https://github.com/ayutaz/mecari), intended as a TTS front end.
  - Upstream's public Tokyo-type model (`mecari_prons_pitch.bin`, Apache License 2.0 per the upstream README) decides segmentation and pronunciations.
  - The default **converter** mode (`--keihan`) maps its accents to Keihan type with a learned converter compiled into C++.
  - An optional **two_stage** model (`keihan_e2b_fix1_full_keep.model`, CC BY-SA 4.0, Release asset) and a **rules** mode (comparison only) also exist.
- **No human verification**: nothing was checked by a human. The only gold is Wiktionary's Keihan accent entries, scored word by word on a held-out set of n=850 words.
  - Full (register and nucleus both correct): converter 0.755, two_stage 0.742, B0 (public model + rule table) 0.635, B0′ (Python converter with POS) 0.765.
  - There is no sentence-level gold. On 100 evaluation-only sentences there are only structural checks (0 L1, 0 register inconsistencies).
- **Data**:
  - Wiktionary (CC BY-SA 4.0): 3,362 train pairs for the converter and rule table.
  - Training sentences for two_stage: Wikipedia 50,000 (text not redistributed), Codex-generated Osaka sentences 5,212, CPJD Osaka speaker 250 (CC BY-SA 4.0).
  - Only 3,077 / 5,212 of the Codex sentences carry a Kansai marker, below the 70% pilot gate.
  - UniDic (BSD-3-Clause): dictionary, function-word list and goshu.
  - JMD: not used.
  - Open models (gpt-oss-120b, Qwen3-Swallow, Gemma 4): pilots only. They failed the pre-registered gates (`gate.json`), and none of their output was used.
  - Claude: wrote code and the 100 evaluation sentences, and no training data (`claude_records` 0).
- **Limits**:
  - A single generator (Codex).
  - Silver labels derived from rules and the converter.
  - Known errors, e.g. 雨 comes out H1.
  - No nucleus beyond the 6th mora of a content word.
  - No POS in stage 1.
  - The web demo analyzes multi-line input as one lattice.
- **Licenses**:
  - Code: Apache License 2.0.
  - Keihan model and Wiktionary-derived data: CC BY-SA 4.0.
  - Binaries embed Wiktionary-derived converter weights and rule table, distributed under CC BY-SA 4.0 (see `NOTICE`).
