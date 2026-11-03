# mecari pron converter

Converts Hiragana readings to pronunciations, optionally using the spelling
information to guide the conversion.

Examples:

Spelling | Reading | Pron
-------- | ------- | ---------------
武井       | たけい     | たけい (not たけー)
女王       | じょおう    | じょおー (not じょーう)

To use the converter, download the pre-trained pronunciation aligner model
(`mecari_pron_aligner.bin`) from
[GitHub Releases](https://github.com/google/mecari/releases).

## `mecari_pron_aligner.bin`

Data as a `mecari::japanese_pron_aligner::PronAlignerDataFbs` FlatBuffer. Load
it from disk with `mecari::japanese_pron_aligner::LoadPronAlignerDataFromFile`
(`//mecari/pron_converter:pron_aligner_data_file_loader`) or from an in-memory
buffer with `mecari::japanese_pron_aligner::PronAlignerData::FromFlatBuffer`
(`//mecari/pron_converter:pron_aligner_data`).
