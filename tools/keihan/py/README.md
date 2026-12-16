# keihan-tools

京阪式アクセントのフォークで使う Python の道具（データ、規則、評価、学習の補助）。`uv run` で動かす。

データの出典と件数、評価、限界、ライセンスはモデルカード [`docs/keihan/MODEL_CARD.md`](../../../docs/keihan/MODEL_CARD.md)、ファイルごとのライセンスは [`data/keihan/LICENSE-DATA.md`](../../../data/keihan/LICENSE-DATA.md)。

## 依存パッケージ

本体（`dependencies`）は `requests` と `python-dotenv`（vast.ai の操作、`keihan_tools.vast`）。版は `uv.lock` で固定（requests 2.34.2、python-dotenv 1.2.4。`uv lock --check` で lock と pyproject の食い違いを確かめる）。次は dependency group で入る（`uv run` は既定で dev を入れ、dev は converter を含む）。

| group | パッケージ | 用途 | ライセンス |
|---|---|---|---|
| （本体） | requests、python-dotenv | vast.ai の API、.env からの API キーの読み込み | Apache-2.0、BSD-3-Clause |
| dev | pytest | テスト | MIT |
| converter | scikit-learn | 東京式 -> 京阪式の変換器の学習（`keihan_tools.converter fit`）。推論には要らない | BSD-3-Clause |
| converter | numpy, scipy, joblib, threadpoolctl | scikit-learn の依存 | BSD-3-Clause ほか（numpy は BSD-3-Clause AND 0BSD AND MIT AND Zlib AND CC0-1.0） |
| converter | mecab-python3 | 表層の解析（語種・品詞・ノード数）。変換器の特徴と B5 の語種の表 | BSD |
| converter | unidic-lite | MeCab の辞書（UniDic 2.1.2） | パッケージ MIT、同梱の UniDic は BSD-3-Clause |

`tools/keihan/train_keihan.sh` は `uv run --locked` で、lock の版だけを使う。

## 変換器（E2b）

- 学習: `uv run python -m keihan_tools.converter fit --out ../../../data/keihan/rules/converter.json --metrics ../../../data/keihan/rules/converter_metrics.json`
  （Wiktionary の train 側だけ。seed 20261216。scikit-learn の lbfgs は決定的で、同じ版なら同じ重みになる）
- 辞書の書き換え: `uv run python -m keihan_tools.converter rewrite-dic --dic <dic_keihan.ltsv> --converter ../../../data/keihan/rules/converter.json --out <out.ltsv>`
- 重みは Wiktionary 由来（CC BY-SA 4.0）。帰属は `data/keihan/LICENSE-DATA.md`。

## C++ に移した変換器（E2c）

C++ の `mecari_analyze_main --keihan`（既定の京阪式の解析、変換器のモード）が使う変換器。特徴は表層・読み・拍数・東京の核だけ（公開モデルの出力には品詞が無いので、品詞も MeCab も使わない）。詳しくは `docs/keihan/converter.md`。

- 学習（train 側の交差検証で c1 / c2 / c3 と C を選ぶ）:
  `uv run python -m keihan_tools.converter fit-cpp --out ../../../data/keihan/rules/converter_cpp.json --metrics ../../../data/keihan/rules/converter_metrics.json`
- 機能語の表層の表（1 段目の出力の jsonl から。文脈の中の MeCab で数え、片側の二項検定で p < 0.05 のときだけ閉じたリストを上書き）:
  `uv run python -m keihan_tools.converter_cpp function-table --input <mcorpus を持つ jsonl>`
- C++ の生成（`mecari/keihan/tokyo_to_keihan_converter.cc`。テストで作り直しとのバイト一致を確かめる）:
  `uv run python -m keihan_tools.converter_cpp generate`
- 突き合わせの正解の TSV（`mecari/keihan/testdata/converter_golden_*.tsv`。公開モデルが要る）:
  `uv run python -m keihan_tools.converter_cpp golden --model <公開モデル>`
- 評価: `uv run python -m keihan_tools.e2_eval word --model <公開モデル> --keihan-mode converter --bin-dir <E2c 以降のバイナリ>`、
  `... struct ...`、`... parity --stage1 <1 段目の mcorpus> --cpp <変換器のモードの mcorpus>`

## 機能語のリスト（`data/keihan/rules/function_words.txt`）

UniDic の辞書（本家の `import_unidic_main` で作った `dic.ltsv`）から作り直す:
`uv run python -m keihan_tools.function_words --dic <dic.ltsv>`（既定の出力は `data/keihan/rules/function_words.txt`）。
コミットしたファイルとバイト単位で同じになることを `tests/test_function_words_cli.py` で確かめる
（本物の `dic.ltsv` が無ければその検査は飛ばす。場所は `KEIHAN_UNIDIC_DIC`）。C++ に埋め込むには続けて `converter_cpp generate`。

## 生成文と vast.ai（`keihan_tools.gen`、`keihan_tools.vast`）

C2 の生成文（Codex と、試作だけのオープンモデル）を作った道具。作業ブランチ `feat/keihan-gen` から、履歴ではなくファイルとして取り込んだ。
手順と出力は [`data/keihan/gen/README.md`](../../../data/keihan/gen/README.md)。

- `keihan_tools.vast`: vast.ai のインスタンスの起動・破棄と費用の台帳。入口は `session()`（with 文）だけ。
  - API キー: `VAST_API_KEY`、または `KEIHAN_DOTENV`（`VAST_API_KEY` を書いた .env のパス）。既定のパスは持たない。
  - 台帳: `KEIHAN_VAST_LEDGER`（既定 `/root/keihan-work/vast_costs.jsonl`）。全体の上限 US$20。
  - SIGINT・SIGTERM・SIGHUP（2 回目の Ctrl-C を含む）を受けても、インスタンスを破棄して台帳に書いてから終わる。
    SIGTERM・SIGHUP のときの終了コードは 128+信号番号。SIGKILL は受けられないので、vast.ai のコンソールで `keihan-` のラベルを確かめる。
- `keihan_tools.gen.codex_runner`: Codex CLI（Windows 側）を WSL から呼ぶ。出力を書かせる Windows のドライブ上の一時ディレクトリを
  `KEIHAN_WIN_TMP`（WSL から見たパス）か引数 `win_tmp` で与える（既定値なし）。
- `keihan_tools.gen.run_c2` / `run_mass`: 試作・関門・量産。リポジトリの外の場所は `KEIHAN_C2_WORK`、`KEIHAN_CPJD_DIR`、`KEIHAN_WIKI_SENTENCES`。
- `keihan_tools.train_remote`（E2 の学習）も同じ `keihan_tools.vast` を使う。

## 開発用のスクリプト（`tools/keihan/*.sh`）

WSL（Ubuntu）の開発環境のための補助。製品の一部ではない。

- `bazel.sh`: clang と libc++ でビルド・テストする（同時に 1 本、`--jobs` は最大 12）。
  `MECARI_BUILD_ROOT`（`llvm/` と `tools/` を置いたディレクトリ）、`BAZEL_DISK_CACHE`、`JOBS` で差し替える。
- `push.sh`: **WSL の開発用の補助**。WSL 側の git に GitHub の資格情報が無い環境で、Windows の `git.exe` を使って今のブランチを origin へ push する。
  WSL 以外では使わない（普通の `git push` でよい）。
- `train_keihan.sh`: vast.ai で京阪モデルを学習する（`docs/keihan/training.md`）。`KEIHAN_LLVM_LIB` か `MECARI_BUILD_ROOT` で libc++ の場所を与える。
- `compat_check.sh`: 本家と同じ出力かを確かめる（`docs/keihan/compat.md`）。

## 使っていない道具（消さずに残している）

人による評価は行わない（ユーザーが確認・評価をしないと決めた。2026-12-15）ので、次は作ったが使っていない。
D1・D2・C2 の判断の経緯を残すために置いてある。

- 確認ページ `tools/keihan/review/*` と、その項目を作る `keihan_tools.review_items`。C2 の確認項目 `tools/keihan/review/c2_review_items.jsonl` も判定されていない。
- 評価文の金データへの変換 `python -m keihan_tools.eval_sentences gold`（確認結果が無いので、金データは作っていない）。
- 金データでの採点（B4b）: `keihan-eval phrase` と `evaluate.mora_pitch_acc`。
- `keihan_tools.two_stage_probe`（2 段構成の発音制約の試し）。Task 0.2 の検証（`docs/keihan/spike-two-stage.md`）で使ったきりで、今の手順では使わない。
