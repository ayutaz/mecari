# 関西弁（大阪市内）の生成データ（Task C2）

このディレクトリの文と規則は、すべて Codex（`codex exec`）と Apache-2.0 のオープンモデルが書いたものです。
Claude は指示文とコードだけを書き、文・規則の中身を書いたり、選んだり、並べ替えたりしていません。
各レコードには `source`（`codex` / `open-llm`）と `generator` が入っています。

このディレクトリと、それを作ったコード（`tools/keihan/py/src/keihan_tools/gen/`、`tools/keihan/py/src/keihan_tools/vast.py`）は、
作業ブランチ `feat/keihan-gen` から **履歴ではなくファイルとして** 取り込んだものです（履歴の扱いはユーザーが決める）。
下に出てくるコミット ID（`819da1b` など）は、そのブランチの履歴のものです。

## ユーザーの確認は行わない

ユーザーは確認・評価をしないと決めた（2026-12-15）。確認ページの 20 件（`tools/keihan/review/c2_review_items.jsonl`、規則 10・比較 10。人の評価をしないので使っていない）は
作ったが、**判定されていない**。自然率による生成元の選び方（以前この README に書いていた手順）は使わず、
次の事前に決めた機械的な関門で選んだ（controller の判断）。Claude は文を読んで選んでいない。

## 量産（Step 3）

### 生成元の選び方: 試作に対する機械的な関門

`keihan_tools.gen.mass.gate`（数値と合否は `gate.json`）。関門のコード（`mass.py`）は結果を出す前にコミットした（`feat/keihan-gen` のコミット `819da1b`）。

- (a) **入力の写し率**: 変換課題で、空白と句読点を除いた出力が入力の標準語文と同じ割合。**30% 以下**で合格。
- (b) **大阪弁の標識率**: 全出力のうち、指示文に挙げた文法標識（文末の や／ねん／やん、否定の へん／ひん、はる）を
  1 つ以上含む割合。**70% 以上**で合格。標識は正規表現での近似（`mass.MARKERS`。「や」は文末か、けど／から／し が続く節末だけ）。
- (c) **行数の不一致**: 行数が指示と合わなかった課題の数。1 つでもあれば、その生成元の試作を捨てて 1 回だけ作り直し、
  それから判定する（試作は 4 生成元とも不一致 0 だったので作り直しは無し）。
- 合格したすべての生成元に、量を均等に割り振る。

| 生成元 | (a) 写し | (b) 標識あり | (c) 不一致 | 判定 |
|---|---|---|---|---|
| `codex` | 0/7（0%） | 7/10（70%） | 0 | 合格 |
| `gpt-oss-120b` | 0/7（0%） | 6/10（60%） | 0 | 不合格 |
| `qwen3-swallow-32b` | 1/7（14%） | 4/10（40%） | 0 | 不合格 |
| `gemma-4` | 1/7（14%） | 6/10（60%） | 0 | 不合格 |

合格は **codex** だけだったので、量産はすべて Codex が書いた（オープンモデルは使わず、vast.ai も起動していない）。

**境界に敏感な結果である**: 試作は各 10 文しかなく、1 文の違いで合否が変わる。Codex の (b) は 7/10 でちょうど境界にあり、
標識が 1 文少なければ不合格だった。gpt-oss-120b と Gemma 4 も 6/10 で、1 文多ければ合格だった。
標識の正規表現（近似）の細部でも結果は変わりうる。閾値は事前に決めた値のまま変えていない。

### 量と指示文

- 規則表: Codex の表のうち機械的な検査を通った 51 件（ユーザーの確認なし）。
- 指示文: 試作 v2 と同じ組み立て（`mass.prompt`）。見本は CPJD 大阪話者の対訳 8 組を、標準語と大阪弁が同じ対を除いてバッチごとに
  固定シードで入れ替える。自由生成だけ、重複を減らすために話題を 1 行足した（`mass.TOPICS` の 20 話題を順に使う）。
  指示文の ID は `c2-mass-convert-v2` / `c2-mass-free-v2`。
- 変換 4,200 文（15 文ずつ 280 回）: CPJD の標準語文のうち大阪話者が読んでいない方のセット（common_set1）250 文と、
  Wikipedia 文（`/root/keihan-work/silver/wiki_50k.txt`、B5 の銀コーパスと同じ抽出）から、仮名・漢字・読点だけで句点で終わる
  10〜30 字の文を固定シードで 3,950 文（`mass.conversion_sources`）。D2 の評価文と同じ文は入力からも除いた。
  Wikipedia 文は学習にだけ使い、再配布しない（設計の方針）。そのため Wikipedia 文を変換した行は **このリポジトリに置かない**（下記）。
- 自由生成 1,400 文（20 文ずつ 70 回）。変換 75%・自由 25%。
- 行数が指示と違えば同じ指示で 1 回だけ作り直し、それでも違えばそのバッチを捨てる（`mass.run_batch`）。

### 失敗型の検査と除外（規則だけ。別モデルによる検査は使っていない）

`mass.fail_types`: 入力の写し、禁止リスト（まんねん・でっせ・どす・神戸の「〜とう」）、指示や説明の混入（「標準語」「大阪弁に」
「以下の」「出力」など）、英字、長さ（句読点を除いて 4 字未満か 60 字超）、「やで」が 2 回以上、平仮名なし。
次に D2 の評価文（`data/keihan/eval/claude_eval_sentences.jsonl`、読むだけ。量産の時点では `feat/keihan-review` にあった、バイト単位で同じファイル）と完全一致する文、
評価文と **10 字以上の部分文字列**（空白・句読点を除く）を共有する文（`mass.eval_overlap`）、
最後に重複（空白・句読点を除いて同じ文、先のバッチの文を残す）を落とした。

### 結果

- 残った文: **5,212 文**（変換 3,927、自由 1,285）。
  - このリポジトリの `codex.jsonl`: **1,525 文**（CPJD の文を変換した 240 文と自由生成 1,285 文）。
  - Wikipedia 文を変換した **3,687 文** はリポジトリの外の `/root/keihan-work/c2/codex_wiki.jsonl`（同じ形式）。
    リポジトリには文を含まない索引 `codex_wiki_index.json`（件数・`input_id`・入力と出力の SHA-256）だけを置く。
    `mass.build` は Wikipedia 由来の行をリポジトリ側に書かない（置き場が無ければ止まる）。
  - Step 3 の最初のコミット（`feat/keihan-gen` の `521f910`）では Wikipedia 由来の行も `codex.jsonl` に入れていた。次のコミットで取り除いたが、
    git の履歴には残っている（履歴の書き換えはユーザーが決める）。
- 落とした文: 388 文（入力の写し 227、重複 108、指示・説明の混入 42、評価文と 10 字以上一致 4、英字 3、評価文と同じ 3、禁止リスト 1）。捨てたバッチ: 0。
  落とした文は学習に入れないので、作業ディレクトリ（`/root/keihan-work/c2/mass/rejected.jsonl`）に置き、コミットしていない。
- 各行に `source`（`codex`）、`generator`、`prompt_id`、`created_at`、`meta`（課題・バッチ・入力文と ID・話題・モデル・含まれる標識）を入れた。
- `mass_manifest.json`: 生成元ごとの件数と、**Claude の出力が 0 件**であること（`claude_records: 0`）。
- 参考（判定には使っていない）: 残った 5,212 文のうち (b) の標識を含むのは **約 3,080 文**（3,077 文、59%）で、
  試作での Codex の 70% より低い。Wikipedia の書き言葉の文を変換したものは、文末が「〜した」などのまま標識を含まないことが多い。
- 「指示や説明の混入」で落ちた 42 文は、すべて「以下の」に当たったもの（Wikipedia の文の「以下の〜」が変換後も残ったもの。
  どの語に当たったかを機械的に数えた）。規則どおりの動作で、内容は見ていない。

### 学習データ全体の組み立て

学習データ（B5 の `build_training_set`）には、このリポジトリの `codex.jsonl`（1,525 文）と、作業ディレクトリの
`/root/keihan-work/c2/codex_wiki.jsonl`（3,687 文）の両方を入れる。合わせて量産 5,212 文で、出典はすべて `source: codex`。
作業ディレクトリのファイルは再配布しない（このリポジトリにも公開物にも入れない）。

### Wikipedia 文の出典

- データ: Hugging Face の `wikimedia/wikipedia`、構成 `20231101.ja`（日本語版 Wikipedia 2023-11-01 のダンプ、CC BY-SA 4.0）。
  https://huggingface.co/datasets/wikimedia/wikipedia
- 使ったのはその parquet の 1 つ（B5 の報告では `ja-00000.parquet`、92,632 記事）。Hugging Face 上の正確なファイル名（シャード名）と
  取得日・ハッシュは **分からない**（記録が見つからない）。調べる場所: B5 の報告（`.superpowers/sdd/2026-12-15-keihan-accent/task-B5-report.md`）、
  抽出スクリプトの元（mecari-eval の `research_notes/Mecari 特化学習の優位性/work/scratch_training/`）。
- 抽出: `tools/keihan/py/scripts/extract_wiki_sentences.py`（mecari-eval のスクリプトを無改変でコピーしたもの、B5）。
  段落を「。」で区切り、12〜80 字で「。」で終わり、仮名を含み、マークアップや変わった括弧を含まない文を取る。
  既存の評価 3 セット（yomi300・fresh_test99・jsut5000）と正規化後に一致する文を除き、シード 20261215 で混ぜて 50,000 文
  （`/root/keihan-work/silver/wiki_50k.txt`）。量産では、その中から上の条件でさらに絞った。

## 進め方の決定（controller の判断）

- Step 1（規則表）と Step 2（試作）を続けて行い、ユーザーは両方をまとめて 1 回で確認する（往復を減らすため）。
- 試作の指示文には **Codex の規則表をそのまま（ユーザー未確認のまま）** 入れた。
  ユーザーが規則 10 件のうち 3 件以上を「違う」と判定した場合は、試作をやり直す。
- 確認に回す規則 10 件は、Codex の規則表から **内容を見ずに** 固定シードの乱数で選んだ
  （`keihan_tools.gen.c2.sample_rule_indices`、シード 20261215。各項目の `meta.rule_index` が規則表での番号）。
  gpt-oss-120b の規則表も作ったが、今回の試作には使っていない（確認もしていない）。
- 規則表には機械的な検査（`keihan_tools.gen.c2.check_rules`）をかけ、壊れた規則を落とす。条件は
  空欄（key・rule・sample のどれか）、自己置換（例が「A → A」、規則に「X」→「X」または「X→X」が 1 組でもある）、禁止リストの語
  （まんねん・でっせ・どす・神戸の「〜とう」）だけで、Claude は中身の良し悪しを判断しない。
  落とした番号と理由は各規則表の `check`（`kept` / `dropped`）に記録し、`rules` は元のまま残す。
  Codex の表は 53 件中 2 件（13「へんのです→へんのです」、49「よかった→よかった」）、
  gpt-oss-120b の表は 35 件中 2 件（27「ある」→「ある」、31「が」→「が」など）が落ちた。
  試作（v1）の指示文には Codex の 53 件をすべて入れたので、**落ちた 13 と 49 も入っている**。
  controller の判断で試作はやり直さず、記録だけにした（53 件中 2 件で、どちらも細部の記述のため）。
  確認に回す規則 10 件は、検査を通った 51 件から同じシード（20261215）で選んだ。番号（`meta.rule_index`、
  元の表での番号）は 6, 10, 12, 20, 23, 28, 34, 38, 41, 46 で、修正前（6, 10, 12, 19, 22, 27, 33, 37, 40, 47）とは違う。

## ファイル

| パス | 中身 |
|---|---|
| `rules/codex.json` | Codex の変換規則表（`rules` が規則の配列。`key` / `rule` / `sample`） |
| `rules/gpt-oss-120b.json` | gpt-oss-120b の変換規則表（同じ指示文） |
| `pilot/<generator>.jsonl` | 試作の文（生成元ごとに 10 文: 変換 7 + 自由 3）。`meta` に課題・入力文・モデル ID。確認ページでは文末の句点だけ表示用にそろえる（このファイルは変えない） |
| `pilot/prompts/*.txt` | 試作の指示文（4 生成元に同じ文面を渡した）。`*.json` は入力文と見本の番号 |
| `tools/keihan/review/c2_review_items.jsonl` | 確認ページの項目（このディレクトリには置かない。判定はされておらず、使っていない） |
| `gate.json` | 生成元の関門の数値と合否 |
| `<generator>.jsonl` | 量産した文（Step 3）のうち再配布できるもの（CPJD の変換と自由生成）。今回は `codex.jsonl` だけ |
| `<generator>_wiki_index.json` | Wikipedia 文を変換した行の索引（件数・`input_id`・SHA-256。文は含まない。文は作業ディレクトリ） |
| `mass_manifest.json` | 量産した文の件数・出典・Claude の出力 0 件・除外の内訳 |

確認ページの比較項目は、表示上同じ文を 1 候補にまとめ（対応表は `ラベル → [生成元, ...]`）、
表示位置は Williams 方格で決める（`c2.position_order`）。4 問ごとに、各生成元が各位置に 1 回ずつ来て、
すぐ前に来る生成元の組（12 通り）も 1 回ずつになる。まとめた候補は、その生成元に割り当てた位置のうち 1 つを
固定シードで選んで置く（`c2.merged_slot`。いつも前に来るわけではない）。まとめる前の位置は 10 問で各生成元が
各位置に 2〜3 回ずつ。

生成元の対応表（どの候補がどのモデルか）は、ブラウザが読む場所の外の
`/root/keihan-work/c2/c2_review_key.json` に置き、コミットしていません。
生の出力（整形前）は `/root/keihan-work/c2/raw/` にあります。

## 生成元

| generator | モデル | 取得元 | ライセンス |
|---|---|---|---|
| `codex` | Codex CLI 0.173.0（`codex exec`、設定の既定モデル gpt-6.1-sol、推論 medium） | OpenAI | 出力の利用は OpenAI の規約による |
| `gpt-oss-120b` | gpt-oss-120b | https://huggingface.co/openai/gpt-oss-120b | Apache-2.0 |
| `qwen3-swallow-32b` | Qwen3 Swallow 32B RL v0.2 | https://huggingface.co/tokyotech-llm/Qwen3-Swallow-32B-RL-v0.2 | Apache-2.0 |
| `gemma-4` | Gemma 4 31B（instruction tuned） | https://huggingface.co/google/gemma-4-31B-it | Apache-2.0 |

**条件の違い**: Codex は `codex exec` で **エージェントとして** 動く（考える手順やツールを自分で使える）のに対し、
オープンモデルは指示文を **1 回のメッセージ** として受け取り、1 回の応答で答えている（chat completion 1 回）。
比較の結果にはこの条件差も含まれる。

オープンモデルは vast.ai の GPU 1 台（A100 SXM4 80GB）で vLLM（`vllm/vllm-openai:v0.32.0-cu129`）を使い、順に配信した。
SSH は使わず、onstart で起動した制御サーバ（`keihan_tools/gen/ctl_server.py`、トークン必須）に HTTP でモデルを切り替えさせた。
（修正ラウンド 1 から: vLLM はインスタンス内の 127.0.0.1 だけで待ち受け、外に公開するのは制御サーバのポートだけ。
vLLM へはトークン付きで制御サーバの `/v1/` 中継を通す。`/status` のログ末尾などに出るトークンは `***` に置き換える。）
サンプリングは全モデル temperature 1.0（それ以外は vLLM の既定）。配信の設定は `run_c2.serve_args`
（3 モデルとも 1 つ目の設定で起動できた。gpt-oss は `--reasoning-parser openai_gptoss`、Qwen は `qwen3`、
Gemma は `gemma4` で思考部分を本文から分けている。Gemma は画像入力を 0 にした文章のみの設定）。
このイメージの torchcodec は `libnvrtc.so.13` が無くて読み込めず vLLM が起動しないため、制御サーバが
ImportError を出すだけの同名パッケージ（shim）を PYTHONPATH の先頭に置いて無効化した（音声・動画は使わない）。

vast.ai の費用（台帳 `/root/keihan-work/vast_costs.jsonl`、この段階の合計 US$0.80）: 成功した 1 回が US$0.35
（オファー価格は US$1.064/h だったが、260GB のディスク料金が別にかかり実際は約 US$1.39〜1.42/h。修正ラウンド 1 から
見積もりはディスク料金込みの実効単価で行い、`--max-price` もその上限。段階の上限 US$6 は、台帳のこの段階の支出に
今回の見積もりを足して確かめる）。
ほかに失敗した起動が 4 回（Docker Hub に届かないホスト 2 台、torchcodec の問題 2 回）で計 US$0.44。
どれも破棄済みで、終了後に vast の API でインスタンスが 0 件であることを確認した。

## 指示文

- 規則表: 言語処理学会 第32回年次大会 C1-10「LLM の生成する方言テキストを音声合成したデータによる
  音声言語モデルの方言理解能力向上」（三森・藤田・水本、SB Intuitions、CC BY 4.0）付録 A の
  「方言翻訳規則生成プロンプト」の「〇〇弁」に「大阪弁」を入れ、末尾に本プロジェクトの指定
  （大阪市内・現代の口語、仮名ベース、否定形 へん／ひん の分布、禁止リスト）を足したもの
  （`keihan_tools.gen.c2.RULES_PROMPT`）。
  https://www.anlp.jp/proceedings/annual_meeting/2026/pdf_dir/C1-10.pdf
- 試作: 大阪市内・現代の口語、禁止リスト（TV 風の「やで」多用、まんねん／でっせ、どす、〜とう）、
  Codex の規則表、CPJD 大阪話者の対訳見本 8 組、8〜25 モーラ。課題は 2 つ。
  - 変換 7 文: CPJD の標準語文のうち大阪話者が読んでいない方のセット（common_set1）から、
    8〜20 文字の文を固定シードの乱数で 7 文。
  - 自由 3 文: 大阪弁らしい構文（や／ねん／やん、へん／ひん、はる など）を使った文。
  - 見本は課題（呼び出し）ごとに固定シードの乱数で入れ替え、同じ課題では 4 生成元に同じ見本を渡した。
- 出力は機械的に整形しただけ（思考タグ・行頭の番号や記号・「大阪弁:」の除去、空行の除去）。
  v1 では行数が指示と違う場合は先頭から指示数だけ使っていた（`meta.lines_returned` に実際の行数。v1 の試作は
  全生成元で行数が一致）。修正ラウンド 1 からは、行数が違う課題は **課題ごと捨て**、`pilot/<generator>.discarded.json` に記録する。
- 見本: 修正ラウンド 1 から、標準語と大阪弁が同じ CPJD の対（M003 の 61 組）は見本から除く（指示文は v2）。
  v1 の見本には同一の対が変換で 2 組（M003-003, M003-133）、自由作文で 1 組（M003-161）入っていた。

## CPJD（見本と変換元の文）

- CPJD: Crowdsourced Parallel Speech Corpus of Japanese Dialects（高道 慎之介・猿渡 洋、東京大学）
- 取得元: https://ss-takashi.sakura.ne.jp/corpus/cpjd/cpjd_text-only_ver1.zip
  （プロジェクトページ https://sites.google.com/site/shinnosuketakamichi/research-topics/cpjd_corpus）、
  ver.1（2023-04-18）、テキストのみ。sha256 `4a14fffb5c37a89802366636cda1312681ade38449235a50ee680e8a227e4dd0`
- ライセンス: CC BY-SA 4.0。大阪弁話者は M003（`speaker-info.csv` の `oosaka-ben`、対訳は common_set2）。
- `pilot/prompts/*.txt` には CPJD の文がそのまま入っている（CC BY-SA 4.0）。
  CPJD を元に変換させた文も CC BY-SA 4.0 の継承対象として扱う。
- 量産の変換元の Wikipedia 文（日本語版、CC BY-SA 4.0）を元に変換させた文も、同じく CC BY-SA 4.0 の継承対象として扱う。

## 再現

リポジトリの外に要るもの（どれも同梱しない）:

- CPJD のテキスト（`cpjd_text-only_ver1`、上の URL）。`KEIHAN_CPJD_DIR` で場所を与える。
- Wikipedia の 50,000 文（B5 の銀コーパスと同じ抽出。`KEIHAN_WIKI_SENTENCES`）。量産の変換元に使う。
- 作業ディレクトリ（`KEIHAN_C2_WORK`。生の出力・計画・バッチ・落とした文・Wikipedia 由来の行 `codex_wiki.jsonl` を置く）。
- Codex CLI（Windows 側。`KEIHAN_WIN_TMP` に Windows のドライブ上の一時ディレクトリを WSL のパスで与える）。
- オープンモデルの試作（`run_c2 open`）だけ: vast.ai の API キー（`VAST_API_KEY` か `KEIHAN_DOTENV`）。費用の台帳は `KEIHAN_VAST_LEDGER`。

Codex とオープンモデルの出力は毎回変わるので、同じ文は再現しない。再現できるのは手順と、コミットした出力からの集計
（`run_mass gate` は `pilot/` から `gate.json` を作り直す。`created_at` 以外は同じになることを確かめた）。

```
cd tools/keihan/py
uv run python -m keihan_tools.gen.run_c2 codex-rules
uv run python -m keihan_tools.gen.run_c2 codex-pilot
uv run python -m keihan_tools.gen.run_c2 open --max-price 1.5 --est-hours 2.5
uv run python -m keihan_tools.gen.run_c2 review
uv run python -m keihan_tools.gen.run_mass gate
uv run python -m keihan_tools.gen.run_mass plan
uv run python -m keihan_tools.gen.run_mass codex   # 合格した生成元が Codex だけなので open は使っていない
uv run python -m keihan_tools.gen.run_mass build
```
