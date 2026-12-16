# Mecari

Mecari is a C++20 Japanese pronunciation and pitch-accent predictor.

Mecari runs entirely on the CPU, is thread-safe, and its models can be
memory-mapped.

Mecari is a structured-perceptron that predicts the highest-scoring path in a
lattice produced from a lexicon and semiotic and OOV generators. Mecari is not a
morphological analyzer, it does not use or predict morphological features, such
as part-of-speech tags. This enables Mecari to be trained from data sources that
only have pronunciation annotations. Moreover, Mecari can be trained from
partially annotated data. Token boundaries are not annotated, instead all
training data is first retokenized using a [Mecab]-like model constrained by the
annotated pronunciations. Pronunciation annotations of various standards are
supported, e.g. とうきょう or とーきょー, via [fuzzy matching and alignment]. This
approach to data preparation was announced in a [presentation] at the NLP2024
JLR Workshop.

Mecari is trained using an online learning algorithm ([AROW]+[FOBOS]), making it
possible to take a released Mecari model and continue training it on custom
data.

Mecari is powered by data structures and algorithms from [Subako NLP], a
general-purpose NLP kitchen sink library.

[Mecab]: https://github.com/taku910/mecab
[presentation]: https://jedworkshop.github.io/JLR2024/materials/b-2.pdf
[AROW]: https://papers.nips.cc/paper/3848-adaptive-regularization-of-weight-vectors.pdf
[FOBOS]: http://www.aclweb.org/anthology/P/P09/P09-1054.pdf
[Subako NLP]: https://github.com/google/subako-nlp
[Fuzzy matching and alignment]: mecari/fuzzy_pron/README.md

## Features

-   Joint tokenization (SUW) and pronunciation prediction over a Japanese text
    lattice using linear structured-perceptron models.
-   Japanese pitch-accent phrase boundary and accent nucleus prediction using a
    trellis with Viterbi search.
-   Semiotic class verbalization for numbers, dates, times, fractions, ratios,
    monetary amounts, and counter suffixes.
-   Foreign-script to kana conversion.

## Models

Trained models can be found in Releases. The training data for these models is
not open-source but the trained models are available under the Apache 2 license.
All models target Tokyo Standard Japanese (標準語).

Mecari models are released in 5 variants

Model                       | C++ Analyzer class
--------------------------- | ------------------
`mecari_readings_pitch.bin` | `JapaneseAnalyzerLinear<JapaneseLatticeMecari>`
`mecari_readings.bin`       | `JapaneseAnalyzerLinearPronOnly<JapaneseLatticeMecariPronOnly>`
`mecari_prons_pitch.bin`    | `JapaneseAnalyzerLinear<JapaneseLatticeMecari>`
`mecari_prons.bin`          | `JapaneseAnalyzerLinearPronOnly<JapaneseLatticeMecariPronOnly>`
`mecari_tenji.bin`          | `JapaneseAnalyzerLinearPronOnly<JapaneseLatticeMecariPronOnly>`

`readings`, `prons`, and `tenji` refer to the following pronunciation
representation differences:

Text         | `readings` | `prons` | `tenji`
:----------- | :--------- | :------ | :------
東京           | とうきょう      | とーきょー   | とーきょー
平成           | へいせい       | へーせー    | へいせい
は (particle) | は          | わ       | わ
へ (particle) | へ          | え       | え
を (particle) | を          | お       | を

Models with `pitch` in the name also predict pitch accent phrase boundaries and
down pitch positions.

These models are quantized to an 8-bit codebook and have 25% of the smallest
absolute value weights pruned. This has almost no impact on accuracy thanks to
using a margin bonus in training.

The `prons` models can be used for TTS, `readings` models produce traditional
furigana, and `tenji` models produce Braille-compatible readings (used by the
[Tenji](https://github.com/google/tenji) project).

The output of all these models is Hiragana (mecari/japanese_util.h provides a
`mecari::japanese_util::ToKatakana` function for conversion).

### Auxiliary models

The following auxiliary models are also released:

1.  `mecari_pron_aligner.bin` - a model for fine-grained kanji-to-pronunciation
    alignment. Mecari uses short-unit words (SUWs) and this model can be used to
    get a more fine-grained alignment. This model can also be used to convert
    kanji+reading to pronunciation. See
    [mecari/pron_converter/README.md](mecari/pron_converter/README.md).

2.  `mecari_foreign_to_kana.bin` - a model for converting foreign script to
    kana, trained mostly on Latin script data. This model is embedded in all
    Mecari models except `mecari_tenji.bin` and is also provided as a separate
    file for standalone use. See
    [mecari/foreign_script/foreign_to_kana/README.md](mecari/foreign_script/foreign_to_kana/README.md).

## Web Demo

Try the interactive client-side WebAssembly demo at
[https://google.github.io/mecari/](https://google.github.io/mecari/), or see
[`mecari/web_demo/README.md`](mecari/web_demo/README.md) for instructions on
building and running it locally with Bazel.

## Keihan-type accent (fork)

This fork adds Keihan-type (京阪式, Kansai) pitch accents to
`mecari_analyze_main`. A Tokyo-type pitch-accent model (`--model`, e.g.
`mecari_prons_pitch.bin`) decides the segmentation and the pronunciations; its
accents are then converted. Without the Keihan flags, the output is unchanged.

```bash
# Default Keihan-type analysis: the learned Tokyo-to-Keihan converter
# (no second model needed; same as --keihan_mode=converter).
mecari_analyze_main --model=mecari_prons_pitch.bin --keihan --input=in.txt --output=out.ltsv
# Opt-in: a trained Keihan-type model as stage 2, falling back to the converter.
mecari_analyze_main --model=mecari_prons_pitch.bin --keihan_accent_model=keihan.model ...
# For comparison: the earlier rule table.
mecari_analyze_main --model=mecari_prons_pitch.bin --keihan_mode=rules ...
```

LTSV output then has the columns `low_onset` and `pitch`. See
[`docs/keihan/converter.md`](docs/keihan/converter.md) (in Japanese) for the
converter, its accuracy and its limits, and the model card
[`docs/keihan/MODEL_CARD.md`](docs/keihan/MODEL_CARD.md) (in Japanese, with an
English summary) for the data, the evaluation, the known limits (no human has
checked the Keihan accents) and the licenses. The converter weights and the rule
table compiled into the binaries are derived from Wiktionary and are under
CC BY-SA 4.0 (see `NOTICE` and
[`data/keihan/LICENSE-DATA.md`](data/keihan/LICENSE-DATA.md)); the Keihan-type
model for `--keihan_accent_model` is a CC BY-SA 4.0 Release asset.

From Python, [`python/mecari_keihan`](python/mecari_keihan/README.md) runs
`mecari_analyze_main` and returns the tokens as dicts with `low_onset` and
`pitch` (`analyze("雨が降ってるねん")`). This fork's build of the web demo
(`mecari/web_demo`, built as described in its README) has a 京阪式 Keihan
toggle for the pitch models (converter mode, no extra download) that shows the
H/L pitch of each mora in colour. The upstream demo linked above does not have
it. Once this fork's demo is published from its `main` branch, it will be at
[https://ayutaz.github.io/mecari/](https://ayutaz.github.io/mecari/) (not
published yet).

## Building and Testing

Mecari uses [Bazel] and requires a C++20 Clang toolchain.

```bash
bazel test //...
```

Mecari is currently clang-only due to its dependency on [Gloop].

[Bazel]: https://bazel.build/
[Gloop]: https://github.com/abseil/gloop

## History

Mecari was developed by [Taku Kudo](https://github.com/taku910) and
[Gleb Mazovetskiy](https://github.com/glebm) primarily between 2019-2020, with
contributions from other Google employees (notably Yide Liu who designed the
pitch accent prediction features).

Mecari is named after the Mekari Shrine (和布刈神社).

## Disclaimer

This is not an official Google Product.

## License

Unless explicitly noted otherwise, everything is released under the Apache2
license.

See the LICENSE file for the full license text.
