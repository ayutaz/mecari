# Foreign text → hiragana pronunciation model

This is a lattice-based model that converts foreign text to hiragana
pronunciations, for example: emperor → えんぺらー.

The training and test data for the model comes from Mecari dictionaries.

### Implementation details

The model generates romaji rather than hiragana, and romaji is only converted to
hiragana in the final step.

During training, we first align romaji with the text using an EM-aligner
augmented with some supervised data, for example:

```
emperor えんぺらー   [e|e][m|n][p|p][e|e][r|r][or|a-]
```

Then, a vocabulary is built from the aligned spans. \
Finally, we build a lattice and train a Mecari-like model. In training, the
model is not constrained to a particular alignment. The aligned spans are only
used to build the vocabulary.
