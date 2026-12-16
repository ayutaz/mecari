# Mecari WebAssembly Demo

Interactive client-side WebAssembly demo for
[Mecari](https://github.com/google/mecari) — a C++20 Japanese pronunciation and
pitch-accent predictor — compiled with Emscripten and bundled with TypeScript +
[`<subako-nlp-text-lattice>`](https://github.com/google/subako-nlp).

## Features

-   **5 selectable Tokyo Standard Japanese (標準語) models** dynamically loaded and
    decompressed in the browser:
    -   `mecari_readings.bin.xz` (**default**) — traditional hiragana furigana
        readings
    -   `mecari_readings_pitch.bin.xz` — traditional furigana readings +
        pitch-accent phrase boundary and downstep prediction
    -   `mecari_prons.bin.xz` — spoken hiragana pronunciations for TTS
    -   `mecari_prons_pitch.bin.xz` — spoken pronunciations + pitch-accent
        prediction
    -   `mecari_tenji.bin.xz` — Braille-compatible hiragana readings used by the
        [Tenji Demo](https://google.github.io/tenji/)
-   **`<mecari-ruby>` furigana & pitch-accent display** powered by
    `mecari_pron_aligner.bin` (`AlignPronunciationAndDetectTrivialSpans`),
    preserving the original unnormalized input text (`icu::Edits` span mapping),
    with fine-grained per-kanji alignment (`?ruby_coarse=1` to group multi-kanji
    tokens), `<rp>(</rp><rt>...</rt><rp>)</rp>` parentheses, Katakana ruby on
    foreign-script words, rich HTML + plain-text clipboard **Copy**, optional
    semiotic span annotations, trivial-kana hiding (`Omit strict`, `Omit fuzzy`,
    custom equivalences, `Show all`), and pause display modes.
-   **Installable PWA & offline reload**: provides a Web App Manifest
    (`manifest.webmanifest`) and maskable/standard icons for standalone desktop
    and mobile installation, caches downloaded `mecari_*.bin*` models in browser
    `CacheStorage` (`HEAD` freshness check via `ETag` / `Last-Modified` +
    `Content-Length` when online), and precaches the app shell (`sw.js`) so
    previously loaded models work offline across reloads.
-   **Collapsible Analysis Internals (`?internals=1`)** with lazy DOM rendering:
    -   **Input Normalization** (`NormalizeAndRewrite` + `icu::Edits`) 2-row
        diff table (`Original` / `Normalized`).
    -   **Mecari Lattice** (joint SUW tokenization & pronunciation structured
        perceptron paths) and **Pitch Accent Lattice** (accent phrase boundary &
        downstep Viterbi trellis) rendered with `<subako-nlp-text-lattice>`.
-   **京阪式 Keihan toggle (`?keihan=1`, Mecari Keihan fork)**: with a pitch model
    (`Readings + Pitch`, `Pronunciations + Pitch`), converts the predicted
    Tokyo-type accents to Keihan-type (Kansai) ones with the learned converter
    compiled into the WASM (`MecariWebDemoEngine::AnalyzeKeihanConverted`, the
    converter mode of `mecari_analyze_main --keihan`; no extra download), and
    adds a **Keihan pitch** card with the high (H, red) and low (L, blue) pitch
    of each mora, phrase starts and low-onset (低起) phrases. The text is
    analyzed once. Two-stage analysis with a Keihan-type model is not in the UI.
    In Keihan mode the Output ruby shows plain kana (no Tokyo-type pitch marks);
    the pitch is in the card. A `?keihan=1` URL without `model` selects
    `Pronunciations + Pitch` (`mecari_prons_pitch`).
    The whole input is one analysis (as in Tokyo mode), so multi-line input can
    differ from `mecari_analyze_main`, which analyzes each line on its own.
    The Keihan accents have not been checked by any human; see the model card
    [`docs/keihan/MODEL_CARD.md`](../../docs/keihan/MODEL_CARD.md) (in
    Japanese, with an English summary) for the data, accuracy, limits and
    licenses. The WASM embeds the converter weights derived from Wiktionary
    (CC BY-SA 4.0; see `NOTICE`).
-   **Attribution footer (Mecari Keihan fork)**: because the WASM embeds
    Wiktionary-derived data (CC BY-SA 4.0) and a UniDic-derived word list
    (BSD-3-Clause), the page ends with a one-line footer that credits the
    ja.wiktionary contributors and UniDic and links to `NOTICE.txt` and
    `LICENSE-DATA.md`. `build_and_copy_to.sh` copies the repository `NOTICE`
    (as `NOTICE.txt`) and `data/keihan/LICENSE-DATA.md` into the site. Apart
    from this footer, the Tokyo-mode page is unchanged.

## Running Locally

Build the WebAssembly demo with Bazel, stage the static site into a temporary
directory, and start a local HTTP server on port 8000:

```bash
./mecari/web_demo/run.sh
```

Options:

-   `--port <port>`: HTTP port to listen on (default: `8000` or `$PORT`).
-   `--host <host>`: Bind address passed to `python3 -m http.server --bind`.
-   `--dir <dir>`: Staging directory (default: `/tmp/mecari_web_demo`).
-   `--models_dir <dir>`: Directory containing local `mecari_*.bin*` model files
    (`run.sh` symlinks them into `./models/`).

To build and stage a self-contained static directory (copying model files by
default) without starting a server:

```bash
./mecari/web_demo/build_and_copy_to.sh /tmp/mecari_web_demo_site
```

Pass `--symlink-models` to `build_and_copy_to.sh` to symlink model files instead
of copying them.

### Model Files

The demo loads `mecari_*.bin.xz` and `mecari_pron_aligner.bin` from same-origin
`./models/` (or from `?models_base_url=...` when specified in the URL). On
GitHub Pages, `./models/` is populated automatically during deployment from the
latest [GitHub Release](https://github.com/google/mecari/releases).

When running locally, download the model assets from the latest GitHub Release
into a directory and pass `--models_dir /path/to/dir` to
`./mecari/web_demo/run.sh` (or `./mecari/web_demo/build_and_copy_to.sh`).
