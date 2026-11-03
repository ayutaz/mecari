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

#ifndef MECARI_SEMIOTIC_JAPANESE_MONETARY_VERBALIZATION_H_
#define MECARI_SEMIOTIC_JAPANESE_MONETARY_VERBALIZATION_H_

#include <cstddef>
#include <optional>

#include "absl/container/inlined_vector.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_monetary_data/japanese_monetary_data.h"
#include "mecari/semiotic/japanese_monetary_data/japanese_monetary_data.lite.fbs.h"
#include "mecari/semiotic/japanese_number_factorization.h"
#include "mecari/semiotic/japanese_number_verbalization.h"

namespace mecari {

constexpr std::size_t kMonetaryVerbalizationInlineParts =
    kMaxCardinalDigits + 6;

// Arguments:
// `iso4217_code`: Must be uppercase.
//
// `allow_subunits`: If true, subunits can be verbalized separately, e.g.:
//     $2.2 => 2 dollars and 20 cents
//
// `allow_non_country_standalone_subunits` If true, and the integer part is nil,
//   and there is a pron of the subunit with country:
//     0.2米ドル => 20 あめりか せんと
//   else:
//     0.2米ドル => 0.2 あめりかどる
absl::StatusOr<
    absl::InlinedVector<PronAndLexAccent, kMonetaryVerbalizationInlineParts>>
VerbalizeMonetaryFromIso4217Code(
    const JapaneseMonetaryData& monetary_data,
    CurrencyUnitCountryVerbalizationType country_verbalization_type,
    absl::string_view iso4217_code, absl::string_view int_part,
    absl::string_view frac_part, absl::string_view quantity,
    bool allow_subunits = true,
    bool allow_non_country_standalone_subunits = true,
    PronType pron_type = PronType::kProns);

absl::StatusOr<
    absl::InlinedVector<PronAndLexAccent, kMonetaryVerbalizationInlineParts>>
VerbalizeMonetary(
    const CurrencyInfo& currency_info,
    CurrencyUnitCountryVerbalizationType country_verbalization_type,
    DigitsSpan int_part, Digits frac_part, absl::string_view quantity,
    bool allow_subunits = true,
    bool allow_non_country_standalone_subunits = true,
    PronType pron_type = PronType::kProns);

// Returns the fraction part as an integral number of subunits.
// Requires: `!IsEmptyOrAllZero(frac_part_digits)`.
std::optional<Digits> GetAsSubunits(const CurrencyInfo& info,
                                    const Digits& frac_part_digits);

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_JAPANESE_MONETARY_VERBALIZATION_H_
