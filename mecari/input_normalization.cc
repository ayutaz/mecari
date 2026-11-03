// Copyright 2026 Google LLC.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "mecari/input_normalization.h"

#include <memory>
#include <string>
#include <utility>

#include "absl/base/no_destructor.h"
#include "absl/container/flat_hash_map.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "gloop/util/gtl/value_or_die.h"
#include "mecari/util.h"
#include "re2/re2.h"
#include "subako_nlp/unicode/icu_edits.h"
#include "subako_nlp/unicode/normalize_prose_whitespace.h"
#include "subako_nlp/unicode/re2_tracked_rewrite.h"
#include "subako_nlp/unicode/utf8_code_point_iterator.h"
#include "subako_nlp/unicode/utf8_normalize.h"
#include "subako_nlp/unicode/utf8_segment_by_predicate_iterator.h"
#include "unicode/edits.h"
#include "unicode/uchar.h"

namespace mecari {
namespace {
bool IsCircleAlphanumeric(char32_t c) {
  return (c >= U'①' && c <= U'⑳') || (c >= U'Ⓐ' && c <= U'⓿') ||
         (c >= U'🄋' && c <= U'🄌') || (c >= U'🄫' && c <= U'🄯') ||
         (c >= U'🅐' && c <= U'🅩');
}

bool IsCjkCompatibilityCodePointWithSuperscript(char32_t c) {
  return c == U'㍸' || c == U'㍹' || c == U'㎟' || c == U'㎠' || c == U'㎡' ||
         c == U'㎢' || c == U'㎣' || c == U'㎤' || c == U'㎥' || c == U'㎦' ||
         c == U'㎨' || c == U'㎯';
}

bool IsSuperscriptOrSubscript(char32_t c) {
  return c == U'²' || c == U'³' || c == U'¹' ||
         // U+209F will be the highest newly assigned subscript
         // code point in the next Unicode release.
         // https://www.unicode.org/L2/L2024/24221.htm#181-C35
         (c >= U'⁰' && c <= U'\u209F');
}

bool IsNormalizableLetterlikeSymbol(char32_t c) {
  return c == U'ℯ' ||
         // Letter-like symbols that are letters:
         ((U_GET_GC_MASK(c) & U_GC_L_MASK) != 0 &&
          // Marks (currency) symbol
          c != U'ℳ');
}

// Whether the code point should be normalized using NFKC instead of NFC.
bool IsCompatibilityNormalizable(bool for_braille, char32_t c) {
  const UBlockCode block = ublock_getCode(c);
  const auto gc_mask = U_GET_GC_MASK(c);
  if (for_braille && IsCircleAlphanumeric(c)) return false;
  return c == U'ゟ' ||
         (block == UBlockCode::UBLOCK_LETTERLIKE_SYMBOLS &&
          IsNormalizableLetterlikeSymbol(c)) ||
         block == UBlockCode::UBLOCK_MATHEMATICAL_ALPHANUMERIC_SYMBOLS ||
         block == UBlockCode::UBLOCK_HALFWIDTH_AND_FULLWIDTH_FORMS ||

         // E.g. ㌦. Note that units with superscripts would be normalized
         // without them, e.g. ㎢ -> km2, so we exclude them.
         (block == UBlockCode::UBLOCK_CJK_COMPATIBILITY &&
          !IsCjkCompatibilityCodePointWithSuperscript(c)) ||

         // E.g. "🄰".
         block == UBlockCode::UBLOCK_ENCLOSED_ALPHANUMERICS ||
         block == UBlockCode::UBLOCK_ENCLOSED_ALPHANUMERIC_SUPPLEMENT ||
         block == UBlockCode::UBLOCK_ENCLOSED_CJK_LETTERS_AND_MONTHS ||
         block == UBlockCode::UBLOCK_ENCLOSED_IDEOGRAPHIC_SUPPLEMENT ||

         // Ligatures (like "ﬁ")
         block == UBlockCode::UBLOCK_ALPHABETIC_PRESENTATION_FORMS ||
         (for_braille && (gc_mask & U_GC_N_MASK) != 0 &&
          !IsSuperscriptOrSubscript(c));
}

absl::StatusOr<std::string> ApplyUnicodeNormalizationForms(
    bool for_braille, absl::string_view text, icu::Edits* edits) {
  std::string out;
  out.reserve(text.size());
  std::string normalized_segment;
  icu::Edits segment_edits;
  icu::Edits* const segment_edits_ptr =
      edits != nullptr ? &segment_edits : nullptr;
  for (const auto& [segment, compatibility_normalize] :
       subako_nlp::Utf8SegmentsByPredicate(text, [for_braille](char32_t c) {
         return IsCompatibilityNormalizable(for_braille, c);
       })) {
    ABSL_RETURN_IF_ERROR(
        compatibility_normalize
            ? subako_nlp::Utf8NormalizeToNFKC(segment, &normalized_segment,
                                              segment_edits_ptr)
            : subako_nlp::Utf8NormalizeToNFC(segment, &normalized_segment,
                                             segment_edits_ptr));
    out.append(normalized_segment);
    if (edits != nullptr) {
      ABSL_RETURN_IF_ERROR(subako_nlp::AppendEdits(segment_edits, *edits));
    }
  }
  return out;
}

absl::Status ReplaceCodePoints(
    const absl::flat_hash_map<char32_t, absl::string_view>& replacements,
    std::string& text, icu::Edits* edits) {
  std::string out;
  out.reserve(text.size());
  icu::Edits step_edits;
  const auto code_points = subako_nlp::Utf8CodePoints(text);
  for (auto cp_it = code_points.begin(), cp_end = code_points.end();
       cp_it != cp_end; ++cp_it) {
    ABSL_ASSIGN_OR_RETURN((const auto [cp, cp_utf8]), cp_it.Decode());
    if (auto it = replacements.find(cp); it != replacements.end()) {
      const absl::string_view replacement = it->second;
      absl::StrAppend(&out, replacement);
      if (edits != nullptr) {
        step_edits.addReplace(cp_utf8.size(), replacement.size());
      }
    } else {
      absl::StrAppend(&out, cp_utf8);
      if (edits != nullptr) {
        step_edits.addUnchanged(cp_utf8.size());
      }
    }
  }
  if (edits != nullptr) {
    ABSL_ASSIGN_OR_RETURN(*edits, subako_nlp::ComposeEdits(*edits, step_edits));
  }
  text = std::move(out);
  return absl::OkStatus();
}

class RegexpRewriter {
 public:
  RegexpRewriter(absl::string_view left_context, absl::string_view match,
                 absl::string_view right_context, absl::string_view replacement)
      : pattern_(gtl::ValueOrDie(subako_nlp::CompileContextRegexp(
            left_context, match, right_context))),
        replacement_(replacement) {}
  absl::Status Rewrite(std::string& out, icu::Edits* edits) const {
    return subako_nlp::RewriteInContext(
        *pattern_,
        [replacement = replacement_](
            absl::Span<const absl::string_view> matches, std::string& out,
            icu::Edits* edits) -> absl::StatusOr<bool> {
          ABSL_RETURN_IF_ERROR(
              subako_nlp::AppendWithBackrefs(replacement, matches, out, edits));
          return true;  // indicate that a replacement was made
        },
        out, edits);
  }

 private:
  std::unique_ptr<RE2> pattern_;
  absl::string_view replacement_;
};

}  // namespace

absl::StatusOr<std::string> NormalizeText(const NormalizeTextOptions& options,
                                          absl::string_view text,
                                          icu::Edits* edits) {
  using ::subako_nlp::CompileContextRegexp;
  using ::subako_nlp::RewriteInContext;

  if (edits != nullptr) {
    edits->reset();
  }
  ABSL_ASSIGN_OR_RETURN(
      std::string result,
      ApplyUnicodeNormalizationForms(options.for_braille, text, edits));
  static const absl::NoDestructor<
      absl::flat_hash_map<char32_t, absl::string_view>>
      kCodePointReplacements{{
          // These UBLOCK_CJK_COMPATIBILITY code points are not normalized to
          // superscripts with NFKC (NFKC("㎡") = "m2"), so we replace them here
          // instead.
          {U'㍸', "dm²"},
          {U'㍹', "dm³"},
          {U'㎟', "mm²"},
          {U'㎠', "cm²"},
          {U'㎡', "m²"},
          {U'㎢', "km²"},
          {U'㎣', "mm³"},
          {U'㎤', "cm³"},
          {U'㎥', "m³"},
          {U'㎦', "km³"},
          {U'㎨', "m/s²"},
          {U'㎯', "rad/s²"},

          // Remove BiDi marks
          {U'\u200E', ""},
          {U'\u200F', ""},
          {U'\u202A', ""},
          {U'\u202B', ""},
          {U'\u202C', ""},
          {U'\u202D', ""},
          {U'\u202E', ""},
          {U'\u2066', ""},
          {U'\u2067', ""},
          {U'\u2068', ""},
          {U'\u2069', ""},

          // Normalize punctuation
          {U'´', "'"},   // U+00B4 ACUTE ACCENT
          {U'‘', "'"},   // U+2018 LEFT SINGLE QUOTATION MARK
          {U'’', "'"},   // U+2019 RIGHT SINGLE QUOTATION MARK
          {U'‚', "'"},   // U+201A SINGLE LOW-9 QUOTATION MARK
          {U'‛', "'"},   // U+201B SINGLE HIGH-REVERSED-9 QUOTATION MARK
          {U'‐', "-"},   // U+2010 HYPHEN
          {U'‑', "-"},   // U+2011 NON-BREAKING HYPHEN
          {U'‒', "-"},   // U+2012 FIGURE DASH
          {U'–', "-"},   // U+2013 EN DASH
          {U'—', "-"},   // U+2014 EM DASH
          {U'―', "-"},   // U+2015 HORIZONTAL BAR
          {U'−', "-"},   // U+2212 MINUS SIGN
          {U'⸺', "-"},   // U+2E3A TWO-EM DASH
          {U'⸻', "-"},   // U+2E3B THREE-EM DASH
          {U'﹣', "-"},  // U+FE63 SMALL HYPHEN-MINUS
          {U'－', "-"},  // U+FF0D FULLWIDTH HYPHEN-MINUS

          // Soft hyphen (U+00AD) is used to indicate where words may be broken
          // internally for text display, and only affects visual presentation
          // in the line breaking of formatted text. As it can occur
          // word-internally, we unconditionally remove it.
          {U'\u00AD', ""},

          // The word joiner (U+2060, WJ) is a format character in Unicode used
          // to indicate that word separation should not occur at a position,
          // when using scripts that do not use explicit spacing.
          //
          // Mecari does not handle this character and the input may not agree
          // with our dictionaries on what constitutes a word, so we remove it.
          //
          // Note that we do NOT remove the zero-width joiner (U+200D) because
          // it is used for Emoji, such as "🧑🏽‍❤‍🧑🏻".
          {U'\u2060', ""},

          // Replace some CJK Compatibility Ideographs with CJK Unified
          // Ideographs.
          //  TODO: Add all code points from:
          // https://en.wikipedia.org/wiki/CJK_Unified_Ideographs#CJK_Compatibility_Ideographs
          {U'﨑', "崎"},
      }};
  ABSL_RETURN_IF_ERROR(
      ReplaceCodePoints(*kCodePointReplacements, result, edits));
  if (!options.for_braille) {
    ABSL_RETURN_IF_ERROR(subako_nlp::NormalizeProseWhitespace(
        {.remove_leading = true,
         .remove_trailing = true,
         .is_whitespace = mecari_util::IsWhitespace},
        result, edits));
  }
  return result;
}

absl::Status ApplyRewrites(std::string& text, icu::Edits* edits) {
  // Replace Choonpu around numbers (common typo) with half width dash.
  static const absl::NoDestructor<RegexpRewriter>
      kChoonpuBetweenNumbersRewriter{"\\d", "ー", "\\d", "-"};
  ABSL_RETURN_IF_ERROR(kChoonpuBetweenNumbersRewriter->Rewrite(text, edits));

  // Replace "=" to "・" around Katakana because "=" can be used as a separator
  // in a foreign name. Normalizing it to "・" avoids confusion with the
  // mathematical usage of "=".
  static const absl::NoDestructor<RegexpRewriter> kEqualBetweenKatakanaRewriter{
      "[\\p{Katakana}ー]", "=", "\\p{Katakana}", "・"};
  return kEqualBetweenKatakanaRewriter->Rewrite(text, edits);
}

}  // namespace mecari
