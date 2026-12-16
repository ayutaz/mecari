# 京阪式（大阪ミナミ）アクセント版 Mecari 実装計画

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 公開 Mecari の分割・発音をそのまま使い、京阪式アクセント（句頭・式・核）を付けるフォーク版 Mecari と京阪モデルを作り、フォークの GitHub Release で公開する。

**Architecture:** C++ に京阪モード（式ビット、特殊拍の核、`^L` 記法、互換の状態 ID）を足し、2 段構成（公開モデル→京阪モデル）で推論する。学習データは Wiktionary の京阪語彙、規則変換の銀コーパス、Codex とオープンな LLM で生成した関西弁の文から Python で作る。互いに依存しない 4 つの流れ（A: C++、B: データ、C: 文の生成、D: 確認ページ）を別ワークツリーで並列に進め、統合後に学習・評価・公開する。

**Tech Stack:** C++20 / Bazel（bzlmod）/ Clang・libc++（LLVM 23 プリビルト、WSL2 Ubuntu 24.04）、gtest、Python 3.12 + uv + pytest、Codex CLI（`codex exec`）、vLLM（vast.ai GPU）、vast.ai CLI、素の HTML/JS（確認ページ）。

**Spec:** `docs/superpowers/specs/2026-12-15-keihan-accent-design.md`
補助資料（読み取りのみ）: `<mecari-eval>/research_notes/Mecari 特化学習の優位性/kansai_model_design.md`（以下「設計メモ」）、試作パッチ `.../work/kansai/kansai_prototype.patch`（`b4318e1` 基準）、LLM 調査 `<mecari-eval>/reports/関西弁 学習文 LLM 選定.md`。

## Global Constraints

- 東京式の互換: 公開モデル `mecari_prons_pitch` を読み込んだ既定の出力は、フォークの `main`（`8c688b8`）の無改造ビルドとバイト単位で同じ（JSUT 5000・yomi300・fresh_test99 で 100%）。
- 京阪モードの読み（発音）は 1 段目（公開モデル）と 100% 一致。2 段目が食い違う文は 1 段目の分割・発音を出し、アクセントは規則変換で付ける。
- 新しい出力項目（`low_onset`、高低列）は京阪モードか、フラグ指定時だけ出す。
- ラベルは `(phrase_start, low_onset, type)`。L1（低起の句頭で type=1）は禁止。京阪モードでは ん・ー・っ の核を許す。
- 特徴キー用の状態 ID: 東京式は `(type<<1)|ps`（0..63）、`AfterDownPitch=64`、`Null=255` のまま。低起だけ `0x80|(type<<1)|ps`。内部の候補インデックスは密な `(type<<2)|(low<<1)|ps`。
- mcorpus 記法: `^` 高起の句頭、`^L` 低起の句頭、`!` 核。
- `accent_system`（0=東京, 1=京阪）はモデル設定に埋め込む。学習 CLI は `--ja_accent_system=tokyo|keihan`。プロセス全体のスイッチは使わない。
- **Claude（Claude Code・サブエージェントを含む）の出力を学習データに入れない。** 例文、語のリスト、ラベル、データの選別・審査、規則表の中身が対象。学習用の関西弁の文は Codex（`codex exec`）と Apache 2.0 のモデル（gpt-oss-120b、Qwen3 Swallow 32B、Gemma 4）だけが書く。Claude が書いてよいのはコードと評価専用の文。
- 使わないデータ: JMD の音声、NHK などの市販辞典、Llama 系・PLaMo・旧 Gemma 1〜3・xAI の出力。
- ライセンス: コードは Apache 2.0、京阪モデルと Wiktionary 由来データは CC BY-SA 4.0。
- 語単位の評価は Wiktionary の取り置き 20%（学習から除外）。分割の乱数シードは `20261215`。
- ユーザーの確認は合計 300 件以内（生成モデル比較 30、規則表 10、語 100、学習文の抜き取り 30、評価文 100、Wiktionary 抜き取り 30）。
- vast.ai は合計 20 ドルまで。確認なしで立ててよいが、使い終えたらすぐ破棄し、金額を報告する。`.env` は読まない・表示しない（スクリプトが実行時に環境変数として読むのはよい）。
- **ローカル（手元の PC）の GPU は一切使わない。** GPU は vast.ai 上の LLM の生成にだけ使う。
- **Mecari の学習（1 万文以上）はすべて vast.ai の CPU インスタンスで行う**（ユーザーの決定。手元の PC の負荷を減らすため）。手元で動かすのは、ビルド、単体テスト、数十文規模のトイ学習だけ。手元のビルドは同時に 1 つ、`--jobs=12` まで。
- 作業ごとにコミットしてプッシュする（`.claude/skills/commit-push-per-task/SKILL.md`）。`main` への反映はユーザーに確認。本家 `google/mecari` には出さない。
- Python は uv（`uv add`）。ユーザーに見せる文章は日本語。

## Review Focus

1. **Claude 由来のデータが学習に混ざる**: 学習データを組み立てる処理は、`source` が `claude` の行、または `source` が無い生成文を含む入力で必ず失敗すること（B5 にテスト）。
2. **新しいフラグを付けない東京式の出力が変わる**: 京阪の項目やコード経路が、フラグなし・東京モデルの出力（LTSV/mcorpus/web demo JSON）に 1 バイトでも漏れないこと（A5 の互換ゲートと A6 のテスト）。
3. **東京モードの特殊拍の核の左シフトが消える**: 東京モードでは `^いん!ど` が従来どおり `^い!んど` に直ること（A2 にテスト）。
4. **2 段目で発音が食い違う文**（数字・記号・未知語・関西弁の語が京阪辞書に無い場合）: 1 段目の発音が出て、アクセントは規則変換で付き、件数がログに出ること（A7 にテスト）。
5. **低起の句が助詞をまたぐ・核の後に続く**: `空(^Lそら)を(お)` の「を」が低起を引き継ぎ、核の後は `low_onset=false` に正規化されること（A3 にテスト）。

---

## 作業環境と並列化の取り決め

- **主作業ツリー**: WSL の ext4 上にフォークを clone する（`/root/google-mecari`、`origin`=`ayutaz/mecari`）。Windows 側の `<Windows 側のクローン>` はドキュメント閲覧用で、ビルドには使わない（`/mnt/c` 越しの Bazel は遅い）。
- **並列の流れ**: Task 0.1 の後、Task 0.2（検証）と A・B・C・D を同時に始める。A7 だけは 0.2 の判定を待つ。A・B・C・D はそれぞれ `/root/gm-wt/<track>` に別 clone（ブランチ `feat/keihan-<track>`）として作り、別サブエージェントが進める。各タスクの終わりに自分のブランチへコミット・プッシュする。流れが 1 つ終わるごとに、親が `feat/keihan-accent` へ `--no-ff` でマージしてプッシュする。マージ順は B → D → C → A（A が最大で最後）。
- **Bazel**: 全ワークツリーで `--disk_cache=/root/.cache/bazel-disk` を共有する。手元の負荷を抑えるため、同時にビルドするのは 1 ツリーだけ、`--jobs=12` まで。
- **大きなデータ**（Wikipedia の文、UniDic、学習済みモデル、LLM の生出力のうち大きいもの）は `/root/keihan-work/` に置き、コミットしない。コミットするのは小さな TSV/JSONL（数 MB まで）とスクリプト。
- 既存の資源（読み取りのみで使う）: `/root/mecari-build/llvm`、`/root/mecari-build/tools/bazelisk`、`/root/mecari-build/work/res`（UniDic 辞書 `dic.ltsv`、各種 bin）、`/root/mecari-build/work/models/{public_prons_pitch.bin,s100k_sym,...}`、評価データ `<mecari-eval>/data/{jsut5000,yomi300,fresh_test99}.jsonl`、Wiktionary ダンプと抽出結果 `.../work/kansai/download/` と `.../work/kansai/out/wikt/`、学習スクリプト群 `.../work/scratch_training/scripts/`。

## ファイル構成

| パス | 役割 |
|---|---|
| `tools/keihan/bazel.sh` | LLVM/libc++ のフラグ込みで `bazel build|test` を呼ぶラッパー（試作の `kbuild.sh` を移植、`--disk_cache` 共有） |
| `tools/keihan/compat_check.sh` | 基準バイナリと新バイナリで 3 評価セットの出力を比べる互換ゲート |
| `tools/keihan/py/` | uv プロジェクト `keihan_tools`（データ、評価、生成、vast.ai）。テストは `tools/keihan/py/tests/` |
| `tools/keihan/review/` | 確認ページ（静的 HTML/JS、`uv run python -m http.server` で開く） |
| `mecari/pitch_accent/*` | 京阪モードの本体（設計メモ §1.2 の #1〜#14、#16、#17） |
| `mecari/keihan/` | 2 段推論 `two_stage_analyzer.{h,cc}`、規則変換 `tokyo_to_keihan_rules.{h,cc}`、高低列 `pitch_pattern.{h,cc}` とテスト |
| `data/keihan/` | コミットする小さなデータ（Wiktionary 抽出、規則表、生成文、評価文、確認結果）と `LICENSE-DATA.md` |
| `docs/keihan/` | 利用手順、モデルカード、ライセンス表記 |

---

## 0 章: 準備と 2 段構成の検証（直列）

### Task 0.1: WSL の作業ツリーとビルドの基準

**Files:**
- Create: `tools/keihan/bazel.sh`, `tools/keihan/compat_check.sh`

**Interfaces:**
- Produces: `tools/keihan/bazel.sh <build|test> <targets...>`（終了コードを返す）。`tools/keihan/compat_check.sh <ref_bin_dir> <new_bin_dir> <model> <out_dir>` → 3 セットの差分件数を表示し、1 件でもあれば終了コード 1。基準出力 `/root/keihan-work/ref/{jsut5000,yomi300,fresh99}.{ltsv,mcorpus}`。

- [ ] **Step 1:** `/root/google-mecari` に `feat/keihan-accent` を clone し、`bazel.sh` を書く（`kbuild.sh` のフラグ＋`--disk_cache=/root/.cache/bazel-disk`）。
- [ ] **Step 2:** 無改造の `8c688b8` で `bazel.sh build //mecari:mecari_analyze_main //mecari:mecari_train_main //mecari:mecari_evaluate_main` を実行し、バイナリを `/root/keihan-work/ref-bin/` に複製する。Expected: rc=0。
- [ ] **Step 3:** `bazel.sh test //mecari/pitch_accent/...`。Expected: 全テスト PASS（この結果が以後の基準）。
- [ ] **Step 4:** `compat_check.sh` を書く。jsonl の `text` を 1 行 1 文で流し、`--output_format=ltsv` と `mcorpus` の両方を保存して `cmp` する。基準バイナリ同士で実行し、Expected: 差分 0 件・rc=0。
- [ ] **Step 5:** コミット・プッシュ（`tools/keihan/`）。

### Task 0.2: 2 段構成の発音制約の検証（設計 §6.1 のゲート）

**Files:**
- Create: `tools/keihan/py/` の uv プロジェクト（`uv init --package keihan_tools`、`uv add --dev pytest`）、`tools/keihan/py/src/keihan_tools/two_stage_probe.py`、`tools/keihan/py/tests/test_two_stage_probe.py`、`docs/keihan/spike-two-stage.md`

**Interfaces:**
- Produces: `compare_prons(stage1_mcorpus: Path, stage2_mcorpus: Path) -> ProbeResult(total: int, identical: int, mismatches: list[Mismatch])`。`Mismatch(line_no: int, stage1: str, stage2: str, reason: str)`。`reason` は `missing_candidate | segmentation | pron | other`。

- [ ] **Step 1:** テストを書く: 同一の 2 ファイル → `identical == total`。発音が 1 か所違う 2 行 → `mismatches[0].reason == "pron"`。
- [ ] **Step 2:** `uv run pytest tests/test_two_stage_probe.py -v`。Expected: FAIL（未定義）。
- [ ] **Step 3:** `compare_prons` を実装する（mcorpus の `表層(発音)` 列を発音記号を除いて比べる。アクセント記号 `^ ^L ! _N` は無視）。
- [ ] **Step 4:** テスト PASS を確認。
- [ ] **Step 5:** 実測: 公開モデルで JSUT 5000・yomi300・fresh99 を `--output_format=mcorpus` で解析 → その出力を `s100k_sym` モデル（2 段目の代用）に `--input_format=corpus --apply_markup_constraints --ignore_markup_pitch_accent` で入れる → `compare_prons`。
- [ ] **Step 6:** 結果と食い違いの分類を `docs/keihan/spike-two-stage.md` に書く。**判定**: 一致率 ≥ 99.5% なら 2 段構成で進める。未満なら原因（辞書に無い候補など）の対処を試し、それでも届かなければ A7 を「経路固定のアクセント予測」（設計 §4）で実装する旨をこの文書に記録する。
- [ ] **Step 7:** コミット・プッシュ。

---

## A の流れ: C++ の京阪モード（ワークツリー `feat/keihan-cpp`）

全タスク共通の検証コマンド: `tools/keihan/bazel.sh test //mecari/pitch_accent/... //mecari/corpus/... //mecari:all`。各タスクは、試作パッチの該当ハンク（設計メモ §1.2 の行番号）を出発点にしてよいが、互換 ID（§1.3）とテストはこの計画の値に従う。

### Task A1: ラベルと状態の式ビット、互換の状態 ID（設計メモ #1〜#4）

**Files:**
- Modify: `mecari/pitch_accent/japanese_accent_label.h`, `japanese_accent_state.{h,cc}`, `accent_label.h`, `mecari/base_japanese_node.h`
- Test: `mecari/pitch_accent/japanese_accent_state_test.cc`, `accent_label_test.cc`

**Interfaces:**
- Produces:
  - `struct JapaneseAccentLabel { bool phrase_start; int type; bool low_onset = false; }`
  - `uint8_t EncodeAccentLabel(bool ps, int type, bool low = false)` = `(type<<2)|(low<<1)|ps`（内部の密な候補インデックス）。`bool DecodeAccentLowOnset(uint8_t)`、`DecodeAccentDownPitch` は `>>2`。
  - `JapaneseAccentState(bool ps, int type, bool is_after_down_pitch, bool low_onset = false)`、`bool low_onset() const`、`uint8_t id() const`（**特徴キー用の互換 ID**）、`uint8_t dense_index() const`。
  - `int NumRegularStatesForMoraCount(int m)` = `4*(m+1)`。
  - `AccentLabel::set_{predicted,oracle}_accent(ps, type, low)`、`{predicted,oracle}_low_onset()`。

- [ ] **Step 1: 失敗するテストを書く**

```cpp
TEST(JapaneseAccentStateTest, TokyoIdsUnchanged) {
  EXPECT_EQ(JapaneseAccentState(false, 0, false).id(), 0);
  EXPECT_EQ(JapaneseAccentState(true, 3, false).id(), 7);
  EXPECT_EQ(JapaneseAccentState::AfterDownPitch().id(), 64);
  EXPECT_EQ(JapaneseAccentState::Null().id(), 255);
}
TEST(JapaneseAccentStateTest, LowOnsetIds) {
  const JapaneseAccentState s(true, 2, false, /*low_onset=*/true);
  EXPECT_TRUE(s.low_onset());
  EXPECT_EQ(s.id(), 0x80 | (2 << 1) | 1);  // 133
  EXPECT_EQ(s.dense_index(), (2 << 2) | (1 << 1) | 1);  // 11
}
TEST(JapaneseAccentStateTest, RegisterMustMatchBeforeNucleus) {
  // 句頭がまだ核を持たない ^L0 で検証する（type>0 の句頭の後は AfterDownPitch しか続かない）
  const JapaneseAccentState low_head(true, 0, false, true);
  EXPECT_FALSE(low_head.CanTransitionTo(JapaneseAccentState(false, 2, false, false)));
  EXPECT_TRUE(low_head.CanTransitionTo(JapaneseAccentState(false, 2, false, true)));
}
TEST(JapaneseAccentStateTest, StateCount) { EXPECT_EQ(NumRegularStatesForMoraCount(3), 16); }
```
`accent_label_test.cc` に `EncodeAccentLabel(true, 2, true) == 11`、`DecodeAccentLowOnset(11) == true`、`DecodeAccentDownPitch(11) == 2` を足す。既存テストの `id()` の期待値は変えない（変わったら互換違反）。

- [ ] **Step 2:** 検証コマンドで FAIL を確認。
- [ ] **Step 3:** 実装（ID 変換は `japanese_accent_state.cc` の 1 か所にまとめる）。
- [ ] **Step 4:** 検証コマンドで PASS を確認（既存テストも全て）。
- [ ] **Step 5:** コミット・プッシュ。

### Task A2: `accent_system` の通し方と京阪の許可規則（#5〜#8、#13、#14）

**Files:**
- Modify: `japanese_accent_feature_extractor_config.{proto,fbs}`, `japanese_accent_feature_extractor_data_manip.cc`, `japanese_accent_feature_extractor.{h,cc}`, `japanese_analyzer_with_linear_accent_scorer.h`, `train/japanese_analyzer_with_linear_accent_scorer_for_train.h`, `mecari/mecari_train_main.cc`, `mecari/corpus/fix_ja_sentence_accents.{h,cc}`, `mecari/corpus/resegment_sentence.h`, `train/japanese_pitch_accent_trainer.h`, `japanese_pitch_accent_annotation_parser.cc`
- Test: `japanese_accent_feature_extractor_test.cc`, `japanese_analyzer_with_linear_accent_scorer_test.cc`, `mecari/corpus/` の該当テスト

**Interfaces:**
- Consumes: A1 の API。
- Produces: `enum class AccentSystem { kTokyo = 0, kKeihan = 1 }`（`japanese_accent_label.h`）。`JapaneseAccentFeatureExtractor::accent_system() const`。`FixAccentsOnInvalidMora(..., AccentSystem)`、`ResegmentSentence(..., AccentSystem)`（既定引数 `kTokyo`）。学習 CLI `--ja_accent_system=tokyo|keihan`。ノード特徴キーは京阪の低起だけ `AL:^L…`（東京では不変）。

- [ ] **Step 1: 失敗するテストを書く**: ①東京モードの抽出器で低起の候補が `is_allowed=false`、②京阪モードで低起の句頭 type=1 が `is_allowed=false`（L1 禁止）、③京阪モードで「ん」の直後の核が許可、④`FixAccentsOnInvalidMora` が東京では `^いん!ど`→`^い!んど`、京阪では不変、⑤京阪モードの解析器でトレリス列の大きさが `4*(M+1)+1`、東京モードで生成される状態数は従来と同じ。
- [ ] **Step 2:** FAIL を確認。
- [ ] **Step 3:** 実装。プロセス全体のスイッチ（試作の `SetKeepSpecialMoraAccents`）は入れない。
- [ ] **Step 4:** PASS を確認。
- [ ] **Step 5:** コミット・プッシュ。

### Task A3: コーパス表現・記法・式の伝播・整列（#9〜#12、#15）

**Files:**
- Modify: `mecari/corpus.proto`（`Accent.low_onset = 3`）、`japanese_pitch_accent_annotation_parser.cc`、`japanese_corpus_pitch_accent.{h,cc}`、`mecari/japanese_mcorpus_format.cc`、`mecari/io.cc`（LTSV 読み込み）、`mecari/fuzzy_pron/fuzzy_token_to_node_aligner.h`、`mecari/corpus_to_ltsv.cc`、`mecari/japanese_nodes_to_sentence.h`、`mecari/evaluator.cc`
- Test: `japanese_pitch_accent_annotation_parser_test.cc`、`japanese_corpus_pitch_accent_test.cc`、`mecari/corpus_to_ltsv_test.cc`、`mecari/evaluator_test.cc`

**Interfaces:**
- Produces: `void PropagateAccentRegister(Sentence* sentence)`（句頭の式を核までの後続パートへ。核より後は `low_onset=false`）。評価器は式を句頭パートだけで比べる。

- [ ] **Step 1: 失敗するテストを書く**: ①`(^Lはし)` を読んで `low_onset=true, type=0`、`(^Lあめ!)` で `type=2`、`(^いん!ど)` で `type=2`、`(^Lは!し)` はエラー（L1）、②`空(^Lそら)を(お)` を読んで伝播後の「を」が `low_onset=true`、③`雨(^Lあ!め)が(が)` 相当で核の後のパートが `low_onset=false`、④mcorpus→LTSV→mcorpus の往復で `^L` が保たれる、⑤評価器: 句頭の式だけが違う 2 文を不一致と数える。
- [ ] **Step 2:** FAIL を確認。
- [ ] **Step 3:** 実装（mcorpus 読み込み時と再分割後に `PropagateAccentRegister` を呼ぶ。整列器は oracle にトークンパートの式を写す）。
- [ ] **Step 4:** PASS を確認。
- [ ] **Step 5:** トイ学習で試作の結果を再現する: 設計メモ §4 のトイデータ（`.../work/kansai/toy/`）を `--ja_accent_system=keihan` で学習し、held-out で完全一致 5/6 以上、`^L` と `いん!ど` を正しく出すこと。手順を `tools/keihan/toy_keihan.sh` にする。
- [ ] **Step 6:** コミット・プッシュ。

### Task A4: 辞書の京阪語彙型（#16）

**Files:**
- Modify: `mecari/corpus.proto`（語彙アクセントの京阪型）、`mecari/importers/` の辞書 LTSV 読み込み（設計メモの `import.cc:478-545`）、`japanese_accent_feature_extractor.cc`（京阪型を入力特徴に）
- Test: 該当 importer のテスト、`japanese_accent_feature_extractor_test.cc`

**Interfaces:**
- Produces: 辞書 LTSV の新しい列 `keihan_accent`（値は上野式 `H0 H1 H2 … L0 L2 L3 …`、空なら無し）。東京 aType（既存）は入力特徴として残す。特徴キーの接頭辞 `KL:`。

- [ ] **Step 1:** 失敗するテスト: `keihan_accent:L2` を持つ行を読み込み、語彙アクセントとして `(low=true, type=2)` が得られる。`L1` はエラー。列が無い行は従来どおり。東京モードの抽出器は `KL:` 特徴を作らない。
- [ ] **Step 2:** FAIL を確認。 **Step 3:** 実装。 **Step 4:** PASS を確認。
- [ ] **Step 5:** コミット・プッシュ。

### Task A5: 互換ゲート

- [ ] **Step 1:** A1〜A4 のビルドで `tools/keihan/compat_check.sh /root/keihan-work/ref-bin <new-bin> public_prons_pitch.bin /root/keihan-work/compat`。Expected: 3 セットとも差分 0 件。
- [ ] **Step 2:** 差分があれば superpowers:systematic-debugging で原因を直す（状態 ID、特徴キー、エッジ重みキャッシュ `GetCached*StateIndex` が疑わしい。設計メモ §1.3）。
- [ ] **Step 3:** 結果を `docs/keihan/compat.md` に記録し、コミット・プッシュ。

### Task A6: 出力項目（`low_onset`、高低列）

**Files:**
- Create: `mecari/keihan/pitch_pattern.{h,cc}`, `mecari/keihan/pitch_pattern_test.cc`, `mecari/keihan/BUILD`
- Modify: `mecari/corpus_to_ltsv.cc`、`mecari/mecari_analyze_main.cc`（フラグ `--output_keihan_fields`、京阪モデルでは既定で真）、`mecari/web_demo/mecari_web_demo_core.cc`

**Interfaces:**
- Produces: `std::string KeihanPitchPattern(int mora_count, bool low_onset, int type)` → `H`/`L` の列。規則（初版。文献に基づき、ユーザーが確認する）: 高起は核のモーラ（`type`）まで H、その後 L、無核なら全 H。低起は核のモーラだけ H で、それより前と後は L。無核の低起は句の最後のモーラだけ H。拍内下降（例 雨 L2 の単独発話）は核のモーラを H で表す。句の外の助詞は呼び出し側で連結する。LTSV の列 `low_onset`、`pitch`。

- [ ] **Step 1: 失敗するテスト**: `KeihanPitchPattern(2,false,0)=="HH"`（飴）、`(2,false,1)=="HL"`（橋）、`(2,true,0)=="LH"`（箸、単独）、`(2,true,2)=="LH"`（雨、拍内下降は 2 拍目 H で表す）、`(3,true,0)=="LLH"`、`(3,true,2)=="LHL"`、`(3,false,2)=="HHL"`。フラグなしの東京モデルの LTSV に `low_onset`/`pitch` 列が無いこと。
- [ ] **Step 2:** FAIL。 **Step 3:** 実装。 **Step 4:** PASS。互換ゲート（A5 Step 1）を再実行して差分 0。
- [ ] **Step 5:** 規則の表を `docs/keihan/pitch-pattern.md` に書き、ユーザーの確認待ちとして記録。コミット・プッシュ。

### Task A7: 2 段の推論と規則変換の予備

**Files:**
- Create: `mecari/keihan/two_stage_analyzer.{h,cc}`, `mecari/keihan/tokyo_to_keihan_rules.{h,cc}`（B2 が生成する表を埋め込む）、`mecari/keihan/two_stage_analyzer_test.cc`
- Modify: `mecari/mecari_analyze_main.cc`（`--keihan_accent_model=<path>`）、web demo（2 モデルの読み込み）

**Interfaces:**
- Consumes: B2 の `data/keihan/rules/tokyo_to_keihan.tsv`（列: `mora_bucket tokyo_type keihan_label`）から生成した `tokyo_to_keihan_rules.cc`。0.2 の判定結果。
- Produces: `absl::StatusOr<TwoStageResult> AnalyzeTwoStage(const Analyzer& stage1, const Analyzer& stage2, std::string_view text)`。`TwoStageResult{ Sentence sentence; bool fell_back; }`。`KeihanLabel ConvertTokyoToKeihan(int mora_count, int tokyo_type)`。

- [ ] **Step 1: 失敗するテスト**: ①通常の文で、出力の分割・発音が 1 段目と完全に同じ、②2 段目の辞書に無い候補を含む文（テスト用の小さな辞書で再現）で `fell_back==true`、発音は 1 段目、アクセントは `ConvertTokyoToKeihan` の値、③`ConvertTokyoToKeihan(2, 0)` が表の値（H0）。
- [ ] **Step 2:** FAIL。 **Step 3:** 実装（0.2 で 2 段構成が不合格なら、ここで経路固定のアクセント予測を実装し、その旨を ledger に Ruling として残す）。 **Step 4:** PASS。互換ゲート再実行。
- [ ] **Step 5:** コミット・プッシュ。

---

## B の流れ: 語彙・規則・銀データ・評価（ワークツリー `feat/keihan-data`、Python）

共通の検証コマンド: `cd tools/keihan/py && uv run pytest -q`。

### Task B1: Wiktionary の京阪語彙の抽出と取り置き

**Files:**
- Create: `src/keihan_tools/wiktionary.py`, `tests/test_wiktionary.py`, `data/keihan/wiktionary/keihan_entries.tsv`, `data/keihan/wiktionary/split.tsv`, `data/keihan/LICENSE-DATA.md`

**Interfaces:**
- Produces: `parse_accent_template(wikitext: str) -> list[KeihanEntry]`。`KeihanEntry(reading: str, label: str, pos: str, page: str)`（`label` は上野式 `H0`/`L2`…）。`split_entries(entries, seed=20261215, heldout=0.2) -> dict[str, Literal["train","heldout"]]`（**読み単位**で分け、同じ読みが両側に入らない）。

- [ ] **Step 1: 失敗するテスト**: テンプレート `{{ja-accent-common|region=京阪|h|あめ}}` → `H0`、`a` 型 2 拍 → `H1`、低起 `o` 型 → `L2`、低起 `h` 型 → `L0`（意味は `.../out/wikt/template_src.txt`）。分割は同じ読みが train と heldout に跨らず、heldout 比が 0.2±0.01、シード固定で再現する。
- [ ] **Step 2:** FAIL。 **Step 3:** 実装（試作の `wikt_keihan.py` を移植）。 **Step 4:** PASS。
- [ ] **Step 5:** 2026-12-01 のダンプから全件抽出し、7,592 項目（±0）になることを確認して TSV を書く。`LICENSE-DATA.md` に CC BY-SA 4.0 と帰属を書く。
- [ ] **Step 6:** コミット・プッシュ。

### Task B2: 東京→京阪の規則表

**Files:**
- Create: `src/keihan_tools/rules.py`, `tests/test_rules.py`, `data/keihan/rules/tokyo_to_keihan.tsv`, `data/keihan/rules/ruibetsu_sources.md`

**Interfaces:**
- Consumes: B1 の `split.tsv`（**train 側だけ**で規則を作る）。
- Produces: `fit_majority_rules(pairs) -> dict[(mora_bucket, tokyo_type), str]`、`write_cpp_table(rules, path)`（A7 用の `tokyo_to_keihan_rules.cc` を生成）。`mora_bucket` は `1,2,3,4+`、`tokyo_type` は `heiban|atamadaka|nakadaka|odaka`。

- [ ] **Step 1: 失敗するテスト**: 小さな対の例で多数決が正しい。heldout の読みが規則の学習に使われていない。5 分割交差検証の式＋核の正解率を返す関数が既知の小例で期待値を返す。
- [ ] **Step 2:** FAIL。 **Step 3:** 実装。類別語彙の対応は文献（設計メモ §2a の出典）からだけ取り、出典を `ruibetsu_sources.md` に書く（Claude の知識から書き起こさない）。 **Step 4:** PASS。
- [ ] **Step 5:** 実データで交差検証し、式＋核が 0.667 付近になることを確認（大きく外れたら原因を調べる）。コミット・プッシュ。

### Task B3: UniDic 見出しへの京阪語彙型の付与

**Files:**
- Create: `src/keihan_tools/lexicon.py`, `tests/test_lexicon.py`

**Interfaces:**
- Consumes: B1、B2、A4 の辞書列 `keihan_accent`。UniDic 辞書 `/root/mecari-build/work/res/dic.ltsv`。
- Produces: `annotate_dictionary(dic_ltsv: Path, entries, rules, out: Path, exclude_heldout=True) -> Stats`。出力は `/root/keihan-work/dic_keihan.ltsv`（コミットしない）。Wiktionary 由来は `keihan_accent` に値、規則由来は値＋`keihan_src:rule`。heldout の読みには規則由来の値だけを付ける。

- [ ] **Step 1:** 失敗するテスト: 読み＋品詞が一致する見出しに Wiktionary の型が付く、同音で型が複数ある読みは品詞で選び、選べなければ付けない、heldout の読みに Wiktionary の値が付かない。
- [ ] **Step 2〜4:** FAIL → 実装 → PASS。
- [ ] **Step 5:** 実辞書で件数（Wiktionary 由来・規則由来・無し）を `docs/keihan/lexicon-stats.md` に書く。コミット・プッシュ。

### Task B4: 評価ツール（語単位・文単位と基準線）

**Files:**
- Create: `src/keihan_tools/evaluate.py`, `tests/test_evaluate.py`

**Interfaces:**
- Produces: `word_accuracy(pred: dict[str,str], gold: dict[str,str]) -> WordScores(full, register, nucleus, n)`、`phrase_accuracy(pred_mcorpus, gold_mcorpus) -> PhraseScores(boundary_f1, register_acc, nucleus_acc, full_acc, sentence_exact)`。基準線 `baseline_b0`（公開モデル＋規則変換）、`baseline_b1`（B0＋Wiktionary 辞書引き）。CLI `uv run keihan-eval word|phrase ...`。

- [ ] **Step 1:** 失敗するテスト: 既知の小例で各指標が期待値になる（`^L` の違いは register だけ減る、核位置違いは nucleus だけ減る）。
- [ ] **Step 2〜4:** FAIL → 実装 → PASS。
- [ ] **Step 5:** heldout で B0 を測り、0.667 付近になることを確認。コミット・プッシュ。

### Task B5: 銀コーパスと学習データの組み立て

**Files:**
- Create: `src/keihan_tools/silver.py`, `src/keihan_tools/build_training_set.py`, `tests/test_silver.py`, `tests/test_build_training_set.py`

**Interfaces:**
- Consumes: 公開モデルの mcorpus 出力（1 段目）、B3 の辞書、B2 の規則、C2 の生成文 JSONL（`text, source, generator, prompt_id`）、JMD/CPJD のテキスト。
- Produces: `label_sentence(stage1_mcorpus_line, lexicon, rules) -> str`（`^`/`^L`/`!` を付けた mcorpus。句頭語の型を辞書→規則の順で引き、式保存（複合語は前部の式）を適用、漢語 2 字は例外）。`build_training_set(inputs: list[Path], out: Path) -> Manifest`（出典ごとの件数を `manifest.json` に記録）。

- [ ] **Step 1: 失敗するテスト**: ①`label_sentence` が辞書にある句頭語の型を使い、無ければ規則を使う、②`build_training_set` は `source=="claude"` の行で例外、③`source` 欄の無い生成文で例外、④heldout の読みだけからなる語は Wiktionary の値を使わない、⑤出典ごとに件数が manifest に入る。
- [ ] **Step 2〜4:** FAIL → 実装 → PASS。
- [ ] **Step 5:** Wikipedia 文 5 万文（既存の抽出スクリプト `extract_wiki_sentences.py` を流用）で銀コーパスを作り、`/root/keihan-work/silver/` に置く。コミット・プッシュ（コードのみ）。

---

## C の流れ: 関西弁の文の生成（ワークツリー `feat/keihan-gen`、Python）

### Task C1: 生成の仕組み（Codex と vast.ai 上の vLLM）

**Files:**
- Create: `src/keihan_tools/gen/{codex_runner.py,vllm_runner.py,prompts.py,store.py}`, `src/keihan_tools/vast.py`, `tests/test_gen_store.py`, `tests/test_vast.py`

**Interfaces:**
- Produces: `generate(generator: Literal["codex","gpt-oss-120b","qwen3-swallow-32b","gemma-4"], prompt: Prompt, n: int) -> list[GenRecord]`。`GenRecord(text: str, source: Literal["codex","open-llm"], generator: str, prompt_id: str, created_at: str)`。`store.append(records, path)`（生成元ごとに `data/keihan/gen/<generator>.jsonl`）。`vast.py`: 公開の入口は `with vast.session(...) as inst:` だけ（C1 の判断で単体 `launch()` は廃止。破棄と台帳記録は非 daemon のワーカースレッドが 1 回だけ行う。`inst.deadline_at` を `generate(..., deadline_at=)` に渡す）、`cost_so_far() -> float`（API キーは `python-dotenv` で `.env` から実行時に読む。表示しない）。予算残額が足りなければ起動しない。
- Codex は `codex exec --skip-git-repo-check -o <file> "<prompt>"` の形で呼ぶ（正確な引数は `codex exec --help` で確認して ledger に記録）。

- [ ] **Step 1:** 失敗するテスト: `store` が `source` を必ず書く、`vast.launch` は累計費用＋見積もりが 20 ドルを超えると例外、`destroy` が呼ばれずにプロセスが終わる経路が無い（`with` 文で使う設計にし、例外時も破棄されることをモックで確かめる）。
- [ ] **Step 2〜4:** FAIL → 実装 → PASS。
- [ ] **Step 5:** コミット・プッシュ。

### Task C2: 規則表の生成、比較用の試作、量産

**Files:**
- Create: `data/keihan/gen/rules/<generator>.json`, `data/keihan/gen/pilot/*.jsonl`, `data/keihan/gen/<generator>.jsonl`, `data/keihan/gen/README.md`

- [ ] **Step 1: 変換規則表**: Codex と gpt-oss-120b に、標準語→大阪市内の口語の変換規則（仮名ベース、否定形 へん／ひん の分布を含む）を JSON で書かせる（言語処理学会 2026 C1-10 の手順。プロンプトの付録を参照）。D の確認ページで、ユーザーが 10 件を確認する。
- [ ] **Step 2: 試作**: 4 生成元に同じ指示で 10 文ずつ。指示には、大阪市内・現代口語、禁止リスト（TV 風の「やで」多用、まんねん／でっせ、どす、〜とう）、確認済みの規則表、CPJD 大阪話者の対訳見本（毎回入れ替え）、8〜25 モーラを入れる。生成元を伏せて D の比較画面に出す（30 件）。
- [ ] **Step 3: 量産**: ユーザーが選んだ上位 1〜2 生成元で数千文（7〜8 割は標準語文の変換、2〜3 割は大阪弁らしい構文を狙う自由生成）。重複を除き、生成とは別系統のモデルで失敗型を検査して落とす。Claude は選別に関わらない（検査は規則か別モデル）。
- [ ] **Step 4:** vast.ai の費用を報告し、インスタンスが残っていないことを `vastai show instances` で確認。
- [ ] **Step 5:** コミット・プッシュ（各段階ごと）。

---

## D の流れ: 確認ページと評価文（ワークツリー `feat/keihan-review`）

### Task D1: 確認ページ

**Files:**
- Create: `tools/keihan/review/{index.html,review.js,review.css}`, `tools/keihan/review/README.md`, `src/keihan_tools/review_items.py`, `tests/test_review_items.py`

**Interfaces:**
- Produces: 入力 `review_items.jsonl`（`id, kind, text, candidates[{label, pitch}], meta`。`kind` は `model_compare | rule | word | train_spot | eval_sentence | wikt_spot`）。出力 `review_results.json`（`id, verdict: ok|ng, corrected, note`）。モーラごとの高低を色で表示し、「正しい／違う」と高低の修正ができる。`model_compare` は生成元を伏せ、順番を乱す。

- [ ] **Step 1:** 失敗するテスト（Python）: `make_items(kind, ...)` が上限件数（kind ごとの予算）を超えない、`model_compare` の項目に生成元名が入っていない。
- [ ] **Step 2〜4:** FAIL → 実装 → PASS。
- [ ] **Step 5:** `uv run python -m http.server` で開き、Playwright で 1 件を判定して `review_results.json` が保存されることを確かめる。コミット・プッシュ。

### Task D2: 評価用の関西弁の文（Claude が書く。評価専用）

**Files:**
- Create: `data/keihan/eval/claude_eval_sentences.jsonl`（各行 `source: "claude", train_forbidden: true`）

- [ ] **Step 1:** 文単位の評価に使う関西弁の文を 100 文書く（文末の や／ねん／やん／わ、否定 へん／ひん、はる、関西弁の語を網羅。外来語・漢語・特殊拍の核を含む文も入れる）。
- [ ] **Step 2:** 公開モデル→規則変換（B0）で仮のアクセントを付け、確認ページの `eval_sentence` 項目にする。ユーザーの確認結果を金データとして `data/keihan/eval/gold.mcorpus` に保存する。
- [ ] **Step 3:** コミット・プッシュ。

---

## E 章: 統合・学習・評価・公開（直列）

### Task E1: 統合

- [ ] **Step 1:** B → D → C → A の順に `feat/keihan-accent` へマージし、各マージ後に全テスト（Bazel と pytest）と互換ゲートを実行する。Expected: 全 PASS、互換の差分 0。
- [ ] **Step 2:** プッシュ。

### Task E2: 京阪モデルの学習

**Files:**
- Create: `tools/keihan/train_keihan.sh`, `docs/keihan/training.md`

- [ ] **Step 1:** B5 で学習データを組み立てる（銀コーパス＋生成文＋JMD/CPJD＋B3 の辞書）。manifest に `claude` が 0 件であることを確認。
- [ ] **Step 2:** vast.ai の CPU インスタンスで 1 万文の学習（`--ja_accent_system=keihan`）。バイナリは手元でビルドし、libc++ の共有ライブラリと一緒に送る。B4 で heldout の語単位と、D2 の金データの文単位を測る。
- [ ] **Step 3:** 5 万〜20 万文の学習も vast.ai の大容量メモリの CPU インスタンスで行う（C1 の `vast.py`、予算内。コア数が多く単一スレッド性能も高いものを選ぶ）。設定（epoch 0〜2、AROW の r・c）を数通り試す。
- [ ] **Step 4:** 成功の基準を判定: 語単位の式＋核 > 0.667（目標 ≥ 0.80）、文単位が B0（公開モデル＋規則変換）を上回る。結果を `docs/keihan/training.md` に記録。
- [ ] **Step 5:** コミット・プッシュ（スクリプトと結果。モデルは Release に回す）。

### Task E3: Python から呼べる形と WASM デモ

**Files:**
- Create: `python/mecari_keihan/`（uv パッケージ。`analyze(text) -> list[dict]` が CLI を subprocess で呼び、`low_onset`・`pitch` を含む辞書を返す）、テスト
- Modify: web demo（京阪モデルの切り替え、高低の色表示）

- [ ] **Step 1〜4:** 失敗するテスト（`analyze("雨が降ってるねん")` が各トークンに `pitch` を持つ）→ 実装 → PASS。WASM デモは Playwright で表示を確認。
- [ ] **Step 5:** コミット・プッシュ。

### Task E4: 公開

- [ ] **Step 1:** `docs/keihan/MODEL_CARD.md`（データの出典と件数、生成元ごとの件数、評価値、限界）、ライセンス表記（Wiktionary 寄稿者、JMD、CPJD、UniDic BSD、Mecari Apache 2.0、Codex と各オープンモデルの出力を使ったこと）。CC BY-SA の表記と継承条件を再確認する。
- [ ] **Step 2:** **ユーザーに確認してから** GitHub Release を作る（外部に公開する操作）。
- [ ] **Step 3:** `main` へのマージもユーザーに確認してから行う。
