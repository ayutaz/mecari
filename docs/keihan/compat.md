# 東京式の互換ゲートの記録

フォークのコードで公開モデル（東京式）を読み込んだときの解析結果が、無改造のバイナリとバイト単位で同じかを確かめた記録。設計メモ（`docs/superpowers/specs/2026-12-15-keihan-accent-design.md`）のゴール 4「東京式の互換」の確認にあたる。

## 方法

```
KEIHAN_EVAL_DATA=<評価データの dir> \
  tools/keihan/compat_check.sh <参照バイナリの dir> <新しいバイナリの dir> <モデル> <出力 dir>
```

- 評価データの dir は、評価用リポジトリ `mecari-eval` の `data/`（`jsut5000.jsonl`・`yomi300.jsonl`・`fresh_test99.jsonl` を含む）。環境変数 `KEIHAN_EVAL_DATA` か第 5 引数で渡す。既定値はない（個人のパスをスクリプトに書かないため）。

- 3 つの評価セットの文（`text`）を、両方のバイナリの `mecari_analyze_main` で解析する。
- 出力形式は `ltsv` と `mcorpus` の 2 つ。セットごとに 2 ファイルを `cmp` で比べ、違ったファイルの数を「差分」として数える。
- 差分が 1 つでもあれば rc=1。
- ビルドはどちらも `tools/keihan/bazel.sh build //mecari:mecari_analyze_main`（Clang + libc++、`--config=opt`）。
- 参照バイナリ: `8c688b8` には `tools/keihan/bazel.sh` が無いので、`8c688b8` に `tools/keihan/` のスクリプトと文書だけを足した `68139d6`（`git diff --stat 8c688b8 68139d6` は `.claude/`・`.gitignore`・`docs/`・`tools/keihan/` だけで、C++ とビルド設定は同じ）を checkout してビルドした。
- `bazel-bin` は次のビルドで上書きされ、runfiles はシンボリックリンクの木なので、ビルドのたびに `cp -rL bazel-bin/mecari/mecari_analyze_main bazel-bin/mecari/mecari_analyze_main.runfiles <bin dir>/` で実体を複製して固定する。`compat_check.sh` は `<bin dir>/mecari_analyze_main.runfiles` を `RUNFILES_DIR` に使う。

## 入力（sha256）

| 項目 | 値 |
|---|---|
| 参照バイナリ | `/root/keihan-work/ref-bin/mecari_analyze_main`。無改造の本家 `8c688b8`（2026-12-14）からビルド。`0d87a98ad0c6c3e17a0335c2278427d5699bc8f31a733f4f7d3d681863673e0c` |
| モデル | `/root/mecari-build/work/models/public_prons_pitch.bin`（公開モデル、東京式）。`6ca3ca6343233bf4b853f37ec88de5b331ce6fd71e36b84e30372cb6b6e88281` |
| jsut5000 | `mecari-eval/data/jsut5000.jsonl`（5,000 文）。`d16882603278ac144e3863afa611800db648e6b0ddac4f75c47ec96d6b44116b` |
| yomi300 | `mecari-eval/data/yomi300.jsonl`（300 文）。`0bc012ff56176ff68148cf97ccad31b49afadbf48f9ecc48ac38c54b216f89f1` |
| fresh99 | `mecari-eval/data/fresh_test99.jsonl`（99 文）。`10388c2403c28265d4ffcd41e01fe13d988c703dbe493cb26166dca53ca2f397` |

## 結果の一覧

| 時点 | コミット | 新しいバイナリの sha256 | jsut5000 | yomi300 | fresh99 | 合計 |
|---|---|---|---|---|---|---|
| A5（A1〜A4 のビルド） | `b15dd67` | `c0d1df126838a8609a266fa1db310044fb66ad9a67f0e9e4ec85e3c10dab37b4` | 0 | 0 | 0 | **0** |
| A6（出力項目 `low_onset`・`pitch` を追加） | `ee35541` | `a1d542a5715371226bf75c19a4eac4a7a6d2739275b352f96973c526ab11951d` | 0 | 0 | 0 | **0** |
| A7（2 段の推論 `--keihan_accent_model`） | `01ac02b` | `214e92f8e7fc72a8e89bc114271f018b1cf6f6e58ad56ea0da083580991fa04f` | 0 | 0 | 0 | **0** |
| A7 修正ラウンド 1（規則変換の語の単位、正規化なしの 2 段目） | `65b8e30` | `a6760cd2759a8319766603969348d0228a27d50aa36b7532681e3b55e9c4221b` | 0 | 0 | 0 | **0** |
| E1（統合: data・review・review-text・spike・cpp のマージと後始末） | `feat/keihan-accent` | `a6760cd2759a8319766603969348d0228a27d50aa36b7532681e3b55e9c4221b` | 0 | 0 | 0 | **0** |
| E1 修正ラウンド 1（著作権表記の修正。C++ はコメントだけ） | `feat/keihan-accent` | `a16d7efe02fa249d131ef64a8fbbcafa80c4b1b0c165f7ee27042294dd172f56` | 0 | 0 | 0 | **0** |
| E2c（変換器の C++ への移植、`--keihan` / `--keihan_mode`） | `c6b1c4c` | `fb5e66bbd43385b48ac95d5a8253bb3f97e493ddd113fd8534e573d8eb2570fd` | 0 | 0 | 0 | **0** |
| E2c 修正ラウンド 1（無音の単位、機能語の表、L1 の防止） | `f2d7904` | `03baabf9266e52dac63973386d13ea8e5ebe6abd3e44cbcc7147d94e9e7e9e81` | 0 | 0 | 0 | **0** |
| E3（web デモのコアの変換器のモード、`AnalyzeStage2` の切り出し） | `a5ac916` | `ca0a395d0016cfe77721ae336615b8cc377c9fbec6894ab86c3c95789feb19a7` | 0 | 0 | 0 | **0** |

## A5（2026-12-15）

```
tools/keihan/compat_check.sh /root/keihan-work/ref-bin /root/keihan-work/A5-bin \
  /root/mecari-build/work/models/public_prons_pitch.bin /root/keihan-work/compat
jsut5000: 5000 文, 差分 0 件 (ltsv+mcorpus)
yomi300: 300 文, 差分 0 件 (ltsv+mcorpus)
fresh99: 99 文, 差分 0 件 (ltsv+mcorpus)
total_diffs=0
```

- 新しいバイナリは `feat/keihan-cpp` の `b15dd67`（A1〜A4 と A4 の修正ラウンド 1 を含む）からビルドした。参照バイナリとはハッシュが違う（コードは変わっている）が、出力は同じ。
- 出力は空ではない。ltsv の行数は jsut5000 99,547 行、yomi300 3,307 行、fresh99 2,042 行。mcorpus の行数は文の数と同じ。
- エラー出力（`.err`）はすべて空。京阪式の記法 `^L` は 1 度も出ていない。
- 出力の sha256（参照側と新しい側で同じ）:

| セット | ltsv | mcorpus |
|---|---|---|
| jsut5000 | `d7f326fad40ca45d276e9ea739203a8ab12f30d27a625a2516fea349f6719ae0` | `696be9e1f3a2323f766b3ff54f9d68c395e284bd6a936d895abe42cd795139ae` |
| yomi300 | `b9a422a0d9afb53ba52b1607430020cbec9a78e9c80d72e97932ada9dfacde93` | `84d112c0f528de34987c01c22008094b5ca6fc05096beb11979205ec433cb45d` |
| fresh99 | `bf1cc02bc61115f478874d2d94932b906c3c68eae3b2f2c06b3038e13121093b` | `6ead3b832c1abd604f30ca2d8e2253a3dffd567236caf1570b9d3ebce5c4ebbf` |

- ログ: `/root/keihan-work/A5-logs/compat.log`、`/root/keihan-work/A5-logs/sha256.txt`

## A6（2026-12-15）

```
tools/keihan/compat_check.sh /root/keihan-work/ref-bin /root/keihan-work/A6-bin \
  /root/mecari-build/work/models/public_prons_pitch.bin /root/keihan-work/compat-A6
jsut5000: 5000 文, 差分 0 件 (ltsv+mcorpus)
yomi300: 300 文, 差分 0 件 (ltsv+mcorpus)
fresh99: 99 文, 差分 0 件 (ltsv+mcorpus)
total_diffs=0
```

- A6 で LTSV に `low_onset`・`pitch` 列を足したが、東京式のモデルでは `--output_keihan_fields=true` を付けたときだけ出す。フラグなしの出力は A5 と同じで、6 ファイルの sha256 も A5 の表と同じ。
- `.err` はすべて空。
- ログ: `/root/keihan-work/A6-logs/compat.log`、`/root/keihan-work/A6-logs/sha256.txt`

## A7（2026-12-16）

```
KEIHAN_EVAL_DATA=<評価データの dir> tools/keihan/compat_check.sh /root/keihan-work/ref-bin \
  /root/keihan-work/A7-bin /root/mecari-build/work/models/public_prons_pitch.bin /root/keihan-work/compat-A7
jsut5000: 5000 文, 差分 0 件 (ltsv+mcorpus)
yomi300: 300 文, 差分 0 件 (ltsv+mcorpus)
fresh99: 99 文, 差分 0 件 (ltsv+mcorpus)
total_diffs=0
```

- A7 で `mecari_analyze_main` の行処理を関数で受ける形に整理し、`--keihan_accent_model` を足した。フラグなし（東京式だけ）の出力は A5 と同じで、6 ファイルの sha256 も A5 の表と同じ。
- `.err` はすべて空。
- このゲートは `--keihan_accent_model` なしの出力だけを見る。2 段の出力の分割・発音が 1 段目（公開モデル単独）と同じことは、別に確かめた（タスク A7 の報告）。
- ログ: `/root/keihan-work/A7-logs/compat.log`、`/root/keihan-work/A7-logs/sha256.txt`

## A7 修正ラウンド 1（2026-12-16）

```
KEIHAN_EVAL_DATA=<評価データの dir> tools/keihan/compat_check.sh /root/keihan-work/ref-bin \
  /root/keihan-work/A7-fix1-bin /root/mecari-build/work/models/public_prons_pitch.bin /root/keihan-work/compat-A7-fix1
jsut5000: 5000 文, 差分 0 件 (ltsv+mcorpus)
yomi300: 300 文, 差分 0 件 (ltsv+mcorpus)
fresh99: 99 文, 差分 0 件 (ltsv+mcorpus)
total_diffs=0
```

- 変更は 2 段の経路（`mecari/keihan/two_stage_analyzer`）だけ。出力 6 ファイルの sha256 は A5 と同じ。`.err` はすべて空。
- ログ: `/root/keihan-work/A7-logs/fix1-compat.log`、`/root/keihan-work/A7-logs/fix1-sha256.txt`

## E1 統合（2026-12-16）

```
KEIHAN_EVAL_DATA=<評価データの dir> tools/keihan/compat_check.sh /root/keihan-work/ref-bin \
  /root/keihan-work/E1-final-bin /root/mecari-build/work/models/public_prons_pitch.bin /root/keihan-work/compat-E1-final
jsut5000: 5000 文, 差分 0 件 (ltsv+mcorpus)
yomi300: 300 文, 差分 0 件 (ltsv+mcorpus)
fresh99: 99 文, 差分 0 件 (ltsv+mcorpus)
total_diffs=0
```

- `feat/keihan-cpp` のマージ直後と、後始末（生成ファイル `tokyo_to_keihan_rules.cc` へのライセンスヘッダー追加）の後の 2 回とも total_diffs=0。
- 新しいバイナリの sha256 は A7 修正ラウンド 1 と同じ（統合で C++ の中身は変わらず、ライセンスヘッダーはコメントだけ）。出力 6 ファイルの sha256 は A5 と同じ。`.err` はすべて空。
- ログ: `/root/keihan-work/E1-logs/compat-merge.log`、`/root/keihan-work/E1-logs/compat-final.log`、`/root/keihan-work/E1-logs/compat-final-sha256.txt`

## E1 修正ラウンド 1（2026-12-16）

```
KEIHAN_EVAL_DATA=<評価データの dir> tools/keihan/compat_check.sh /root/keihan-work/ref-bin \
  /root/keihan-work/E1-fix1-bin /root/mecari-build/work/models/public_prons_pitch.bin /root/keihan-work/compat-E1-fix1
jsut5000: 5000 文, 差分 0 件 (ltsv+mcorpus)
yomi300: 300 文, 差分 0 件 (ltsv+mcorpus)
fresh99: 99 文, 差分 0 件 (ltsv+mcorpus)
total_diffs=0
```

- 変更は C++ のコメント（著作権表記）だけ。バイナリの sha256 は E1 と違う（本家のファイルのヘッダーに 1 行足して行番号がずれ、ログやチェックのマクロに埋め込まれる行番号が変わるためと見られる）。出力 6 ファイルの sha256 は A5 と同じ。`.err` はすべて空。
- ログ: `/root/keihan-work/E1-logs/fix1-compat.log`、`/root/keihan-work/E1-logs/fix1-compat-sha256.txt`

## E3（2026-12-16）

```
KEIHAN_EVAL_DATA=<評価データの dir> tools/keihan/compat_check.sh /root/keihan-work/ref-bin \
  /root/keihan-work/E3-bin /root/mecari-build/work/models/public_prons_pitch.bin /root/keihan-work/compat-E3
jsut5000: 5000 文, 差分 0 件 (ltsv+mcorpus)
yomi300: 300 文, 差分 0 件 (ltsv+mcorpus)
fresh99: 99 文, 差分 0 件 (ltsv+mcorpus)
total_diffs=0
```

- C++ の変更は、web デモのコア（`mecari/web_demo/`、`mecari_analyze_main` には入らない）と、`two_stage_analyzer.h` の `AnalyzeStage2` の切り出し（`AnalyzeTwoStage` の中身を関数に分けただけ）。
- 出力 6 ファイルの sha256 は E2c 修正ラウンド 1 と同じ（A5 から変わらず）。`.err` はすべて空。
- 京阪式の出力も変わらないことを確かめた: jsut5000 を E2c 修正ラウンド 1 のバイナリと E3 のバイナリで `--keihan_mode=converter`・`--keihan_mode=rules`（LTSV）と 2 段構成（`--keihan_accent_model`、mcorpus）で解析し、3 つともバイト一致。
- ログ: `/root/keihan-work/e3/logs/compat.log`、`compat-sha256.txt`、`keihan-cli-cmp.log`

## 最終レビューの修正（2026-12-16）

```
KEIHAN_EVAL_DATA=<評価データの dir> tools/keihan/compat_check.sh /root/keihan-work/ref-bin \
  /root/keihan-work/final-bin /root/mecari-build/work/models/public_prons_pitch.bin /root/keihan-work/compat-final
jsut5000: 5000 文, 差分 0 件 (ltsv+mcorpus)
yomi300: 300 文, 差分 0 件 (ltsv+mcorpus)
fresh99: 99 文, 差分 0 件 (ltsv+mcorpus)
total_diffs=0
```

- C++ の変更は、京阪式の変換のあとで京阪式の高低にならない句を H0 にする `ResetInvalidKeihanPhrases`（`two_stage_analyzer.cc`、`converter.md` を参照）。東京式の解析は通らない。
- 出力 6 ファイルの sha256 は E3 と同じ（A5 から変わらず）。`.err` はすべて空。
- 京阪式の出力も変わらないことを確かめた: jsut5000 を E3 のバイナリとこのバイナリで `--keihan_mode=converter`・`--keihan_mode=rules`（LTSV）と 2 段構成（`--keihan_accent_model`、mcorpus）で解析し、3 つともバイト一致（評価文には H0 に直す句がない）。C++ と Python の文単位の突き合わせ（`e2_eval parity`）も 5,399 文すべて一致。
- ログ: `/root/keihan-work/finalfix/logs/compat.log`、`compat-sha256.txt`、`keihan-cli-cmp.log`
