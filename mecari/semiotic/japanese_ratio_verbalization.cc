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

#include "mecari/semiotic/japanese_ratio_verbalization.h"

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

namespace {

// The numerator follows sandhi with category DEFAULT_8.
void ApplyTaiSokuon(
    absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits>* num) {
  auto& pron = num->back().pron;
  if (pron == GetNativeDigitPron(1, PronType::kProns).pron)
    pron = "いっ";
  else if (pron == kTen.pron)
    pron = "じゅっ";
}

}  // namespace

absl::StatusOr<RatioVerbalization> VerbalizeRatio(Digits numerator,
                                                  Digits denominator,
                                                  PronType pron_type) {
  if (numerator.empty() || denominator.empty()) {
    return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
           << "numerator and denominator cannot be empty.";
  }
  RatioVerbalization result;
  ABSL_ASSIGN_OR_RETURN(
      auto numerator_verbalization,
      VerbalizeCardinalFromDigits(numerator, /*zero_rei=*/true, pron_type));
  ApplyTaiSokuon(&numerator_verbalization);
  absl::c_copy(numerator_verbalization, std::back_inserter(result));
  constexpr PronAndLexAccent kTai = {"たい", 1, "対"};
  result.push_back(kTai);
  ABSL_ASSIGN_OR_RETURN(
      auto denominator_verbalization,
      VerbalizeCardinalFromDigits(denominator, /*zero_rei=*/true, pron_type));
  absl::c_copy(denominator_verbalization, std::back_inserter(result));
  return result;
}

absl::StatusOr<RatioVerbalization> VerbalizeRatio(absl::string_view numerator,
                                                  absl::string_view denominator,
                                                  PronType pron_type) {
  if (numerator.empty() || denominator.empty()) {
    return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
           << "numerator and denominator cannot be empty.";
  }
  ABSL_ASSIGN_OR_RETURN(Digits numerator_digits,
                        ParseArabicCardinal(numerator));
  ABSL_ASSIGN_OR_RETURN(Digits denominator_digits,
                        ParseArabicCardinal(denominator));
  return VerbalizeRatio(std::move(numerator_digits),
                        std::move(denominator_digits), pron_type);
}

}  // namespace mecari
