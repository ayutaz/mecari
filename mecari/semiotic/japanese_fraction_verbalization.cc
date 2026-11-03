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

#include "mecari/semiotic/japanese_fraction_verbalization.h"

#include <cstddef>
#include <iterator>
#include <utility>

#include "absl/algorithm/container.h"
#include "absl/container/inlined_vector.h"
#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_number_factorization.h"
#include "mecari/semiotic/japanese_number_verbalization.h"

namespace mecari {

absl::StatusOr<FractionVerbalization> VerbalizeFraction(Digits int_part,
                                                        Digits numerator,
                                                        Digits denominator,
                                                        PronType pron_type) {
  if (numerator.empty() || denominator.empty()) {
    return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
           << "numerator and denominator cannot be empty.";
  }

  FractionVerbalization result;
  ABSL_ASSIGN_OR_RETURN(
      const auto numerator_words,
      VerbalizeCardinalFromDigits(numerator, /*zero_rei=*/false, pron_type));
  ABSL_ASSIGN_OR_RETURN(
      const auto denominator_words,
      VerbalizeCardinalFromDigits(denominator, /*zero_rei=*/false, pron_type));
  std::size_t num_words = numerator_words.size() + denominator_words.size() + 2;

  absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits> int_words;
  if (!int_part.empty()) {
    ABSL_ASSIGN_OR_RETURN(
        int_words,
        VerbalizeCardinalFromDigits(int_part, /*zero_rei=*/false, pron_type));
    num_words += int_words.size() + 1;
  }
  result.reserve(num_words);

  if (!int_words.empty()) {
    absl::c_copy(int_words, std::back_inserter(result));
    constexpr PronAndLexAccent kAnd = {"と", 0};
    result.push_back(kAnd);
  }
  absl::c_copy(denominator_words, std::back_inserter(result));
  constexpr PronAndLexAccent kBun = {"ぶん", 0, "分"};
  constexpr PronAndLexAccent kNo = {"の", 0};
  result.push_back(kBun);
  result.push_back(kNo);
  absl::c_copy(numerator_words, std::back_inserter(result));

  return result;
}

absl::StatusOr<FractionVerbalization> VerbalizeFraction(
    absl::string_view int_part, absl::string_view numerator,
    absl::string_view denominator, PronType pron_type) {
  if (numerator.empty() || denominator.empty()) {
    return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
           << "numerator and denominator cannot be empty.";
  }
  Digits int_part_digits;
  if (!int_part.empty()) {
    ABSL_ASSIGN_OR_RETURN(int_part_digits, ParseArabicCardinal(int_part));
  }
  ABSL_ASSIGN_OR_RETURN(Digits numerator_digits,
                        ParseArabicCardinal(numerator));
  ABSL_ASSIGN_OR_RETURN(Digits denominator_digits,
                        ParseArabicCardinal(denominator));
  return VerbalizeFraction(std::move(int_part_digits),
                           std::move(numerator_digits),
                           std::move(denominator_digits), pron_type);
}

}  // namespace mecari
