# Mecari fuzzy pronunciation matching and alignment

This directory contains fuzzy pronunciation matching and alignment algorithms
that allow Mecari to ingest data sources annotated with different pronunciation
standards.

For example, the word グアバ (guava) may be transcribed as:

*   ぐぁば (gua-ba, 2 moras)
*   ぐゎば (gwa-ba, 2 moras)
*   ぐあば (gu-a-ba, 3 moras)

These 3 readings are transcribed differently but they describe the same
pronunciation (or nearly so) of the word グアバ in practice.

There are several sources of variation in Japanese pronunciation annotation:

1.  Vowel elongation: ああ ≈ あぁ ≈ あー
2.  Diphthongs (aka yōon): りょ ≈ りよ
3.  Historical kana orthography: え ≈ ゑ、が ≈ ぐわ, still in use in named entities
4.  Yotsugana: じ ≈ ぢ、ず ≈ づ (for dialects with no distinction)
5.  Some other cases: ゔ ≈ ぶ、いう ≈ ゆー、 ….

Combination of the above: ばあ ≈ ばぁ ≈ ばー ≈ ゔぁあ ≈ ゔぁぁ ≈ ゔぁー

Some of these may sometimes be used represent slightly different sounds, while
others are always identical. In general, equivalence definition depends on the
downstream task. In Mecari, the match targets are canonical lexicon entries so
the matching is relaxed, allowing for all of the variations above.

Fuzzy alignment can take pitch accent annotation into account, propagating
accents to the closest matching mora in the target sequence.

Example (^ is accent phrase start, ! is placed after the down-pitch mora):

source  | target | result
:------ | :----- | :---------------------------------------------------
^けゔぃ\!ん | けびん    | ^けび\!ん
^ぐぁ\!ば  | ぐあば    | ^ぐあ\!ば - accent mora changed from 1 to 2
^ぐ\!あば  | ぐぁば    | 🚫 cannot align accent position: ぐぁ is a single mora.
^い ^ち   | いち     | 🚫 cannot propagate phrase start boundary
