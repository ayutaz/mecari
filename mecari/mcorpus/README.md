# mcorpus - a markup language for Japanese TTS NLP annotation

Basic example:

```
どこ(^ど!こ)へ(え)行きます(^いきま!す)か(か)?{sil}
```

Pron-only annotation (pitch accent is not annotated):

```
音声{おんせー}合成{ごーせー}
```

Partial annotation (pronunciation of "音声" is not annotated):

```
音声[合成]{ごーせー}
```

## Syntax

Input text is written as-is, with pronunciations and pitch accents enclosed in
`(` `)`. If pitch accent is not annotated, pronunciations are enclosed in `{`
`}` instead.

Pronunciation annotations apply to the left hand-side of the text up to the
previous pronunciation annotation. Alternatively, the span to which the
pronunciation applies can be specified explicitly with `[` `]`.

Special characters that are part of the input text must be escaped with a
<code>&#92;</code>, e.g.`\(`. Special characters are:
<code>{}()[]&lt;&gt;#&#92;</code>.

### Pitch accents

`^` indicates pitch accent boundary (phrase start), `!` is placed after the down
pitch mora:

```
端(^はし)
箸(^は!し)
橋(^はし!)
```

Pitch accent phrase can span multiple words:

```
音声(^おんせー)合成(ご!ーせー)
```

### Partial annotation

To annotate only the pronunciation without pitch accent, use `{` `}` instead of
`(` `)`:

```
音声{おんせー}合成{ごーせー}
```

To not annotate the pronunciation either, omit the annotation and specify the
annotated span explicitly. In the example below, the pronunciation of "音声" is
not specified.

```
音声[合成]{ごーせー}
```

### Whitespace

Whitespace is treated as part of the input text. The `()` `{}` specify
pronunciations for text to the left until the previous annotation, or for the
text enclosed with `[]` brackets.

The following annotations are mostly equivalent:

```
Google Play(^ぐーぐるぷれ!ー)
Google(^ぐーぐる) Play(ぷれ!ー)
```

These annotations have different segmentation but segmentation is ignored when
this is used as training data for Mecari.

### Empty pronunciations

Some text does not result in any pronunciation. You can use `{}` to annotate it
as such:

```
ハインツ[・]{}マーラー
```

### Pauses

Pauses (silences) are annotated with `{sil}`, for example:

```
[『]{sil}ハインツ[・]{}マーラー[』!]{sil}
```

`sil` means a pause of any length. This is different from an empty pron, which
does not result in a pause.

There are also 3 special pronunciations for specifying short, medium, and long
pauses explicitly: `{sil-s}`, `{sil-m}`, and `{sil-l}` respectively.

## Comments

Anything after a `#` until the end of the line is considered a comment. Use `\#`
to escape a literal `#`.

## File format

Each line in the input file is a separate example. Thus, there is currently no
way to annotate examples with newlines.

Mime type: `text/x-mcorpus`. File extension: `.mcorpus`.

### Future extensions

`<` and `>` are reserved as special characters for future extensions.

They can be used in the future for specifying pragmas or additional annotations.

For example, multiline input support can be implemented by specifying an
`<allow_newlines>` pragma on top of the file.

One possible extension that we might need in the future is specifying
alternative pronunciations. It's unclear whether we'll actually need it anytime
soon so it is unspecified for now.

## Internals

Internally, each mcorpus line is converted to an `mecari::AnnotatedSentence`
proto.

Accent annotation are converted to the `PronPart::Accent` equivalents.

The presence of an accent annotation is equivalent to the presence of the
`accent` field on the respective pron part, so that:

*   `(...)`-annotated tokens have the `accent` field set on all of their pron
    parts.
*   `{...}`-annotated tokens do not have the `accent` field on any of their pron
    parts.

Most tokens are converted to normal tokens with `token_type == TOKEN`, except:

*   Unannotated tokens become `LITERAL` tokens with the `*` pron.
*   `{sil}` becomes a `COMPOUND` token.

When used as training data, it is re-segmented, so the input segmentation is
ignored.
