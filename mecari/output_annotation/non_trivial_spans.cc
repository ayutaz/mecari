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

#include "mecari/output_annotation/non_trivial_spans.h"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/fuzzy_pron/japanese_fuzzy_pron_match.h"
#include "mecari/japanese_util.h"
#include "mecari/pron_converter/pron_aligner.h"
#include "mecari/pron_converter/pron_aligner_data.h"
#include "re2/re2.h"

namespace mecari {
namespace {

using Result = std::vector<AlignedPronunciationSpan>;

bool KanaEqualsPronunciation(absl::string_view text,
                             absl::string_view hiragana_pronunciation,
                             const ExactKanaToPronunciationComparison&) {
  return text == hiragana_pronunciation ||
         japanese_util::ToHiragana(text) == hiragana_pronunciation;
}

bool KanaEqualsPronunciation(
    absl::string_view text, absl::string_view hiragana_pronunciation,
    const CustomKanaToPronunciationComparison& config) {
  const std::string hiragana = japanese_util::ToHiragana(text);
  if (config.vowel_eq_choonpu && hiragana_pronunciation == "ー" &&
      (hiragana == "あ" || hiragana == "い" || hiragana == "う" ||
       hiragana == "え" || hiragana == "お")) {
    return true;
  }
  if (config.ha_eq_wa && hiragana == "は" && hiragana_pronunciation == "わ") {
    return true;
  }
  if (config.he_eq_e && hiragana == "へ" && hiragana_pronunciation == "え") {
    return true;
  }
  if (config.wo_eq_o && hiragana == "を" && hiragana_pronunciation == "お") {
    return true;
  }
  return hiragana == hiragana_pronunciation;
}

bool CanMergeSpans(AlignedPronunciationSpan::Type type1,
                   AlignedPronunciationSpan::Type type2,
                   bool merge_trivial_katakana_with_hiragana) {
  if (type1 == type2 ||
      type1 == AlignedPronunciationSpan::Type::kTrivialChoonpu ||
      type2 == AlignedPronunciationSpan::Type::kTrivialChoonpu) {
    return true;
  }
  return type1 != AlignedPronunciationSpan::Type::kNonTrivial &&
         type2 != AlignedPronunciationSpan::Type::kNonTrivial &&
         merge_trivial_katakana_with_hiragana;
}

void AppendResult(bool merge, bool merge_trivial_katakana_with_hiragana,
                  absl::string_view surface, absl::string_view pron,
                  AlignedPronunciationSpan::Type type, Result& result) {
  if (!merge || result.empty() ||
      !CanMergeSpans(result.back().type, type,
                     merge_trivial_katakana_with_hiragana) ||
      &result.back().text.data()[result.back().text.size()] != surface.data()) {
    result.push_back(
        AlignedPronunciationSpan{surface, std::string(pron), type});
  } else {
    result.back().text = absl::string_view(
        result.back().text.data(), result.back().text.size() + surface.size());
    absl::StrAppend(&result.back().pronunciation, pron);
    if (result.back().type == AlignedPronunciationSpan::Type::kTrivialChoonpu) {
      result.back().type = type;
    }
  }
}

bool IsChoonpu(const absl::string_view token) {
  static LazyRE2 kChoonpuRe = {"^ー+$"};
  return RE2::FullMatch(token, *kChoonpuRe);
}

bool IsHiragana(const absl::string_view token) {
  static LazyRE2 kHiraganaRe = {"^[ー\\p{Hiragana}]+$"};
  return RE2::FullMatch(token, *kHiraganaRe);
}

AlignedPronunciationSpan::Type GetTrivialSurfaceType(
    absl::string_view surface) {
  if (IsChoonpu(surface)) {
    return AlignedPronunciationSpan::Type::kTrivialChoonpu;
  }
  if (IsHiragana(surface)) {
    return AlignedPronunciationSpan::Type::kTrivialHiragana;
  }
  return AlignedPronunciationSpan::Type::kTrivialKatakana;
}

// For "exact" and "custom" modes, simply check one span at a time.
template <typename T>
Result DetectTrivialSpans(
    const T& pron_comparison_config, bool merge_trivial_spans,
    bool merge_trivial_katakana_with_hiragana, bool merge_non_trivial_spans,
    absl::Span<const std::pair<absl::string_view, absl::string_view>>
        alignment) {
  Result result;
  for (const auto& [surface, pron] : alignment) {
    if (japanese_util::IsKana(surface) &&
        KanaEqualsPronunciation(surface, pron, pron_comparison_config)) {
      AppendResult(merge_trivial_spans,
                   /*merge_trivial_katakana_with_hiragana=*/
                   merge_trivial_katakana_with_hiragana, surface, pron,
                   GetTrivialSurfaceType(surface), result);
    } else {
      AppendResult(merge_non_trivial_spans,
                   /*merge_trivial_katakana_with_hiragana=*/false, surface,
                   pron, AlignedPronunciationSpan::Type::kNonTrivial, result);
    }
  }
  return result;
}

// Fuzzy matching needs to see up to 3 kana at a time to match,
// necessitating a specialized implementation that does a maximal match
// at every kana span.
template <>
Result DetectTrivialSpans(
    const FuzzyKanaToPronunciationComparison&, bool merge_trivial_spans,
    bool merge_trivial_katakana_with_hiragana, bool merge_non_trivial_spans,
    absl::Span<const std::pair<absl::string_view, absl::string_view>>
        alignment) {
  const char* alignment_surface_end =
      alignment.back().first.data() + alignment.back().first.size();
  const char* alignment_pron_end =
      alignment.back().second.data() + alignment.back().second.size();

  const size_t length = alignment_surface_end - alignment[0].first.data();
  const std::string hiragana_surface = japanese_util::ToHiragana(
      absl::string_view{alignment[0].first.data(), length});

  Result result;
  for (size_t alignment_i = 0; alignment_i < alignment.size(); ++alignment_i) {
    const auto& [surface, pron] = alignment[alignment_i];
    if (!japanese_util::IsKana(surface)) {
      AppendResult(merge_non_trivial_spans,
                   merge_trivial_katakana_with_hiragana, surface, pron,
                   AlignedPronunciationSpan::Type::kNonTrivial, result);
      continue;
    }

    absl::string_view hiragana_surface_until_end = absl::string_view(
        hiragana_surface.data() + (surface.data() - alignment[0].first.data()),
        alignment_surface_end - surface.data());
    absl::string_view pron_until_end(pron.data(),
                                     alignment_pron_end - pron.data());
    int match_length;
    if (FuzzyPronStartsWith(hiragana_surface_until_end, pron_until_end,
                            &match_length) == 0 ||
        match_length < pron.size()) {
      AppendResult(merge_non_trivial_spans,
                   merge_trivial_katakana_with_hiragana, surface, pron,
                   AlignedPronunciationSpan::Type::kNonTrivial, result);
      continue;
    }

    AppendResult(merge_trivial_spans, merge_trivial_katakana_with_hiragana,
                 surface, pron, GetTrivialSurfaceType(surface), result);
    size_t pron_len = surface.size();
    size_t last_alignment_i = alignment_i;
    while (last_alignment_i + 1 < alignment.size() &&
           pron_len + alignment[last_alignment_i + 1].first.size() <=
               match_length) {
      ++last_alignment_i;
      AppendResult(
          merge_trivial_spans, merge_trivial_katakana_with_hiragana,
          alignment[last_alignment_i].first, alignment[last_alignment_i].second,
          GetTrivialSurfaceType(alignment[last_alignment_i].first), result);
    }
    alignment_i = last_alignment_i;
  }
  return result;
}

}  // namespace

std::vector<std::pair<absl::string_view, std::optional<std::string>>>
AlignPronunciationAndOmitTrivialSpans(
    absl::string_view text, absl::string_view pronunciation,
    const AlignPronunciationAndOmitTrivialSpansConfig& config,
    const japanese_pron_aligner::PronAlignerData& pron_aligner_data) {
  std::vector<AlignedPronunciationSpan> aligned =
      AlignPronunciationAndDetectTrivialSpans(text, pronunciation, config,
                                              pron_aligner_data);
  std::vector<std::pair<absl::string_view, std::optional<std::string>>> result;
  result.reserve(aligned.size());
  for (AlignedPronunciationSpan& span : aligned) {
    result.emplace_back(std::move(span.text),
                        span.type == AlignedPronunciationSpan::Type::kNonTrivial
                            ? std::make_optional(span.pronunciation)
                            : std::nullopt);
  }
  return result;
}

std::vector<AlignedPronunciationSpan> AlignPronunciationAndDetectTrivialSpans(
    absl::string_view text, absl::string_view pronunciation,
    const AlignPronunciationAndOmitTrivialSpansConfig& config,
    const japanese_pron_aligner::PronAlignerData& pron_aligner_data) {
  japanese_pron_aligner::PronAlignment alignment =
      japanese_pron_aligner::GetPronAlignment(text, pronunciation,
                                              pron_aligner_data);
  return std::visit(
      [&](const auto& pron_comparison_config) {
        return DetectTrivialSpans(pron_comparison_config,
                                  config.merge_trivial_spans,
                                  config.merge_trivial_katakana_with_hiragana,
                                  config.merge_non_trivial_spans, alignment);
      },
      std::holds_alternative<CustomKanaToPronunciationComparison>(
          config.pron_comparison_config) &&
              std::get<CustomKanaToPronunciationComparison>(
                  config.pron_comparison_config)
                  .IsExact()
          ? ExactKanaToPronunciationComparison{}
          : config.pron_comparison_config);
}

}  // namespace mecari
