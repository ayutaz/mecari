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

#ifndef MECARI_OUTPUT_ANNOTATION_NON_TRIVIAL_SPANS_H_
#define MECARI_OUTPUT_ANNOTATION_NON_TRIVIAL_SPANS_H_

#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "absl/strings/string_view.h"
#include "mecari/pron_converter/pron_aligner_data.h"

namespace mecari {

// Compare kana text to the hiragana pronunciation exactly.
// Katakana text is converted to hiragana before comparison.
struct ExactKanaToPronunciationComparison {};

// Use `FuzzyPronEq` to compare kana to the hiragana pronunciation.
// Katakana text is converted to hiragana before comparison.
struct FuzzyKanaToPronunciationComparison {};

// Compare kana to the hiragana pronunciation exactly, with some optional
// special cases.
// Katakana text is converted to hiragana before comparison.
struct CustomKanaToPronunciationComparison {
  // If true, ー = {あいうえお}.
  bool vowel_eq_choonpu = false;
  // If true, は = わ.
  bool ha_eq_wa = false;
  // If true,  へ = え.
  bool he_eq_e = false;
  // If true, を = お.
  bool wo_eq_o = false;

  // If true, this config is equivalent to `ExactKanaToPronunciationComparison`.
  //
  // Used internally to switch to `ExactKanaToPronunciationComparison`
  // when `IsExact` is `true` because the exact comparison is faster.
  bool IsExact() const {
    return !vowel_eq_choonpu && !ha_eq_wa && !he_eq_e && !wo_eq_o;
  }
};

using KanaToPronunciationComparisonConfig =
    std::variant<ExactKanaToPronunciationComparison,
                 FuzzyKanaToPronunciationComparison,
                 CustomKanaToPronunciationComparison>;

struct AlignPronunciationAndOmitTrivialSpansConfig {
  KanaToPronunciationComparisonConfig pron_comparison_config;
  // If true, consecutive trivial spans are merged.
  bool merge_trivial_spans = true;
  // If `merge_trivial_spans`, this setting controls whether
  // trivial katakana spans are merged with the adjacent hiragana spans.
  bool merge_trivial_katakana_with_hiragana = false;
  // If true, consecutive non-trivial spans are merged.
  bool merge_non_trivial_spans = false;
};

// Aligns the text and pronunciation, and returns a list of
// (text, pronunciation|nullopt) pairs.
//
// Concatenation of the resulting text spans is always equal to the input text.
// Pronunciations are omitted where the text matches the pronunciation,
// where matching is determined based on the `config`.
//
// For example:
//
//    AlignAndOmitTrivialPronunciationSpans(
//      "この話は可笑しい",
//      "このはなしわおかしー",
//      {CustomKanaToPronunciationComparison{
//       .vowel_eq_choonpu = true, .ha_eq_wa = true}},
//      pron_aligner_data
//    ) → {
//      {"この", std::nullopt},
//      {"話", "はなし"},
//      {"は", std::nullopt},
//      {"可", "お"},
//      {"笑", "か"},
//      {"しい", std::nullopt}
//    }
std::vector<std::pair<absl::string_view, std::optional<std::string>>>
AlignPronunciationAndOmitTrivialSpans(
    absl::string_view text, absl::string_view hiragana_pronunciation,
    const AlignPronunciationAndOmitTrivialSpansConfig& config,
    const japanese_pron_aligner::PronAlignerData& pron_aligner_data);

struct AlignedPronunciationSpan {
  absl::string_view text;
  std::string pronunciation;
  enum class Type {
    kNonTrivial,
    kTrivialHiragana,
    kTrivialKatakana,
    kTrivialChoonpu
  } type;

  bool is_trivial() const {
    return type != AlignedPronunciationSpan::Type::kNonTrivial;
  }
};

// Similar to `AlignPronunciationAndOmitTrivialSpans` but always returns
// the pronunciations, indicating whether they are trivial or not with the
// `is_trivial` field.
std::vector<AlignedPronunciationSpan> AlignPronunciationAndDetectTrivialSpans(
    absl::string_view text, absl::string_view hiragana_pronunciation,
    const AlignPronunciationAndOmitTrivialSpansConfig& config,
    const japanese_pron_aligner::PronAlignerData& pron_aligner_data);

}  // namespace mecari

#endif  // MECARI_OUTPUT_ANNOTATION_NON_TRIVIAL_SPANS_H_
