# mecari-keihan

Python から京阪式（関西）のアクセント解析を呼ぶための小さなパッケージ。`mecari_analyze_main` を subprocess で呼び、`--keihan` の LTSV 出力（`low_onset`・`pitch` の列を含む）をトークンごとの辞書にする。依存パッケージは無い（標準ライブラリだけ）。

## 必要なもの

- `mecari_analyze_main`（このフォークの E2c 以降のビルド。`bazel build //mecari:mecari_analyze_main`）。隣に `mecari_analyze_main.runfiles` があれば、`RUNFILES_DIR` が未設定のときに自動で渡す。
- 東京式のピッチモデル（公開モデル `mecari_prons_pitch.bin`）。
- 2 段構成（`mode="two_stage"`）だけ、京阪式のアクセントモデルも要る。

パスは引数か環境変数で渡す（引数が優先。既定値は無い）。相対パスはカレントディレクトリからのパスとして絶対パスにする（`PATH` は探さない）。

| 引数 | 環境変数 | 内容 |
|---|---|---|
| `binary` | `MECARI_BIN` | `mecari_analyze_main` のパス |
| `model` | `KEIHAN_PUBLIC_MODEL` | 東京式のピッチモデル（1 段目） |
| `accent_model` | `KEIHAN_ACCENT_MODEL` | 京阪式のモデル（`mode="two_stage"` のときだけ使う） |

## 使い方

```python
from mecari_keihan import analyze

for t in analyze("雨が降ってるねん"):
    print(t["surface"], t["pron"], t["low_onset"], t["pitch"])
```

- `analyze(text, *, mode="converter", binary=None, model=None, accent_model=None, timeout=None) -> list[dict]`
  - `mode`: `"converter"`（既定。学習した東京式 -> 京阪式の変換器。モデルは公開モデルだけ）、`"two_stage"`（京阪式のモデルでアクセント）、`"rules"`（B2 の規則表。比較用）。CLI の `--keihan_mode` と同じ。
  - `text` は 1 行 1 文。行は改行（LF・CRLF・CR）だけで切る（`\x0c` や U+2028 では切らない）。空行は飛ばす（CLI と同じ）。
  - `timeout`: CLI を待つ秒数（既定は無制限）。超えたら `MecariKeihanError`。
  - 呼ぶたびに CLI を起動してモデルを読み込む（公開モデルで 1 回 0.3〜0.4 秒）。たくさんの文は 1 文ずつ呼ばず、改行でつないで 1 回で渡す。
- 返り値はトークンごとの辞書。キーは LTSV の項目そのまま（値は文字列）に、文の番号 `sentence`（0 から）を足したもの。
  - `surface`、`pron`（`^` 句頭、`^L` 低起の句頭、`>` 句の続き、`!` 核）、`has_preceding_space` など。
  - `low_onset`: 句の式（`"true"` = 低起、`"false"` = 高起）。
  - `pitch`: モーラごとの高低（例 `"LH"`）。
  - 発音の部分が複数あるトークンは、LTSV と同じく部分ごとに空白区切り（例 `pitch: "HH HH HL"`）。アクセントの無い部分は `-`。
  - アクセントの無いトークン（無音 `sil-*` など）は `low_onset`・`pitch` が空文字列。
- `parse_ltsv(output)`: CLI の LTSV 出力だけを読む関数（同じ形の辞書を返す）。
- エラー: `mode` が不正・`accent_model` を two_stage 以外で渡した → `ValueError`。パスの設定が無い・ファイルが無い・CLI が失敗した・時間切れ → `MecariKeihanError`（失敗のときは CLI の終了コードと stderr の末尾を含む）。

高低の規則は `docs/keihan/pitch-pattern.md`、変換器は `docs/keihan/converter.md` を参照。
データ・精度・限界（京阪式のアクセントを人が確かめたことは無い）・ライセンスは、モデルカード [`docs/keihan/MODEL_CARD.md`](../../docs/keihan/MODEL_CARD.md) にまとめてある。
京阪式のモデル（`mode="two_stage"`）は GitHub Release の資産で CC BY-SA 4.0。このパッケージのコードは Apache License 2.0。

## テスト

```
cd python/mecari_keihan
uv run pytest
```

本物のバイナリとモデルを使うテスト（`tests/test_real_binary.py`）は、`MECARI_BIN` と `KEIHAN_PUBLIC_MODEL` が無いと skip する（2 段構成のテストは `KEIHAN_ACCENT_MODEL` も要る）。それ以外（LTSV の読み取り、偽の CLI での引数・環境変数・エラーの確認）はいつでも動く。
