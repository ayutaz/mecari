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

#ifndef MECARI_SEMIOTIC_JAPANESE_DATE_VERBALIZATION_H_
#define MECARI_SEMIOTIC_JAPANESE_DATE_VERBALIZATION_H_

#include <cstddef>
#include <cstdint>

#include "absl/container/inlined_vector.h"
#include "absl/status/statusor.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/pron_type.h"

namespace mecari {

constexpr std::size_t kMaxDayWords = 4;
constexpr std::size_t kMaxMonthWords = 3;
constexpr std::size_t kMaxYearWords = 6;
constexpr std::size_t kMaxRegnalWords = 1;

constexpr PronAndLexAccent kMonthPron = {"がつ", 0, "月"};

enum class RegnalEra { NONE = 0, MEIJI, TAISHO, SHOWA, HEISEI, REIWA };

RegnalEra ParseRegnalEraLatin(char32_t regnal_era);
RegnalEra ParseRegnalEraJapanese(char32_t regnal_era);

// Returns an error if `month` is not in the [1, 12] interval or `day` is not
// in the [1, 31] interval.
absl::StatusOr<absl::InlinedVector<
    PronAndLexAccent, kMaxDayWords + kMaxMonthWords + kMaxYearWords>>
VerbalizeDate(std::uint32_t year, std::uint32_t month, std::uint32_t day,
              PronType pron_type);

// Returns an error if `regnal_year` is invalid, `month` is not in the [1, 12]
// interval or `day` is not in the [1, 31] interval
absl::StatusOr<
    absl::InlinedVector<PronAndLexAccent, kMaxDayWords + kMaxMonthWords +
                                              kMaxYearWords + kMaxRegnalWords>>
VerbalizeRegnalDate(RegnalEra regnal_era, std::uint32_t year,
                    std::uint32_t month, std::uint32_t day, PronType pron_type);

absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxYearWords>>
VerbalizeYear(std::uint32_t year, PronType pron_type);

absl::StatusOr<
    absl::InlinedVector<PronAndLexAccent, kMaxYearWords + kMaxMonthWords>>
VerbalizeYearAndMonth(std::uint32_t year, std::uint32_t month,
                      PronType pron_type);

// Returns an error if `month` is not in the [1, 12] interval or `day` is not
// in the [1, 31] interval.
absl::StatusOr<
    absl::InlinedVector<PronAndLexAccent, kMaxDayWords + kMaxMonthWords>>
VerbalizeMonthAndDay(std::uint32_t month, std::uint32_t day,
                     PronType pron_type);

// Returns an error if `month` is not in the [1, 12] interval.
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxMonthWords>>
VerbalizeMonth(std::uint32_t month, PronType pron_type);

absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxMonthWords - 1>>
VerbalizeMonthNumber(std::uint32_t month, PronType pron_type);

// Returns an error if `day` is not in the [1, 31] interval.
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxDayWords>>
VerbalizeMonthDay(std::uint32_t day, PronType pron_type);

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_JAPANESE_DATE_VERBALIZATION_H_
