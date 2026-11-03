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

#ifndef MECARI_PRON_CONVERTER_PRON_CONVERTER_H_
#define MECARI_PRON_CONVERTER_PRON_CONVERTER_H_

#include <optional>
#include <string>

#include "absl/strings/string_view.h"
#include "mecari/pron_converter/pron_aligner_data.h"

namespace mecari {

namespace japanese_pron_converter {

struct ToPronConversionOptions {
  enum Mode { kForHyojungoTts, kForTenji };
  Mode mode = kForHyojungoTts;
};

// Heuristically converts Japanese reading to pron.
// The conversion is not always perfect.
std::string ToPron(absl::string_view reading,
                   const ToPronConversionOptions& options = {});

// Given any pron/reading-ish representation for surface,
// returns the canonical pronunciation form.
// The conversion is not fast. This function uses PronAligner
// to find character-to-mora alignments to to prevent invalid
// conversions. For example:
//   武井 -> たけい (not たけー).
//   女王 -> じょおー (not じょーう)
//
// If `for_tenji` is true, the conversion will be different from the
// conversion used for speech.
//
// For example:
// Spelling | Reading   | Speech   | Tenji
// ---------|-----------|----------|-----------
// 東京      | とうきょう | とーきょー | とーきょー (same as speech)
// 平成      | へいせい   | へーせー  | へいせい (tenji pron is not elongated)
std::string ToPron(
    const japanese_pron_aligner::PronAlignerData& pron_aligner_data,
    absl::string_view surface, absl::string_view reading,
    const ToPronConversionOptions& options = {});

// Heuristically replace は with わ in the reading.
// は is used instead of わ in IME input and sometimes in readings.
std::string HeuristicallyReplaceHaWithWa(
    const japanese_pron_aligner::PronAlignerData& pron_aligner_data,
    absl::string_view surface, absl::string_view reading);

// Converts a romaji reading to pronunciation while respecting word boundaries.
//
// Example:
// {"SEKAI NO OWARI", "せかいのおわり"} => "せかいのおわり" (unchanged)
// Conversion that does not respect word boundaries would produce
// "せかいのーわり" (wrong).
//
// Handles unmarked long vowels, e.g.:
// {"tohoku", "とうほく"} => "とーほく"
std::optional<std::string> RomajiReadingToPron(absl::string_view surface,
                                               absl::string_view reading);

}  // namespace japanese_pron_converter

namespace pron_converter = japanese_pron_converter;

}  // namespace mecari

#endif  // MECARI_PRON_CONVERTER_PRON_CONVERTER_H_
