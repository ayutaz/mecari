# Japanese counter suffix sandhi

Counter-suffix sandhi is implemented as a set of rules:
`suffix_word_verbalizer_rules.textproto`

Only certain counters are considered for sandhi. The list of counters is
generated from UniDic and Mozc dictionaries.

Some counters are added manually. These are listed in:
`ja_counter_suffixes.ltsv`

To inspect the output of all generated suffixes in a human-readable format, run:

```bash
bazel run -c opt \
  //mecari/counter_suffix:build_suffix_word_verbalizer_data_main -- \
  --dictionary="/path/to/unidic/lex.csv" \
  --mozc_readings_dictionary_dir="/path/to/mozc/src/data/dictionary/" \
  --additional_counter_suffixes_path="${PWD}/mecari/counter_suffix/ja_counter_suffixes.ltsv" \
  --suffix_word_verbalizer_rules_path="${PWD}/mecari/counter_suffix/suffix_word_verbalizer_rules.textproto" \
  --pron_type=readings \
  --output_map_text=/dev/stdout
```

## Number counter suffix lattice populator

The number counter suffix layout manipulation is tricky. Number counter suffix
euphonic changes may modify the number, the counter, or both.

Consider the following lattice:

```dot
digraph g {
  rankdir=LR; ordering="in";
  A1 -> { B1, B2, Y };
  A2 -> { B1, B2, Y };
  A3 -> { B1, B2, Y };
  X -> { B1, B2, Y };
}
```

Now assume the following counter suffix sandhi applies:

```
(A1, B1) -> (A1, B1')
(A2, B2) -> (A2', B2)
(A3, B3) -> (A3', B3')
(A3, B1) -> (A3', B1')
```

This is what the lattice should become:

```dot
digraph g {
  rankdir=LR; ordering="out";
  A1 -> { "B1'", B2, Y };
  A2 -> { B1, Y };
  "A2'" -> { B2 };
  A3 -> { B2, Y };
  "A3'" -> { "B1'", "B3'" };
  X -> { B1, B2, Y };
  "A2'", "A3'", "B1'", "B3'" [shape="box"];
}
```

Additionally, the result of sandhi might match a pre-existing node (on either /
both sides).
