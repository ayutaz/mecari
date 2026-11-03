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

#ifndef MECARI_SEMIOTIC_JAPANESE_TIME_VERBALIZATION_H_
#define MECARI_SEMIOTIC_JAPANESE_TIME_VERBALIZATION_H_

#include <cstddef>
#include <cstdint>
#include <optional>

#include "absl/container/inlined_vector.h"
#include "absl/status/statusor.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/time_zone_data/time_zone_data.h"

namespace mecari {

constexpr PronAndLexAccent kPeriodAM = {"ごぜん", 1, "午前"};
constexpr PronAndLexAccent kPeriodPM = {"ごご", 1, "午後"};

// The maximum hour supported by Japanese time verbalization.
constexpr int kMaxTimeHour = 32;

enum class TimeVerbalizationStyle {
  TWENTY_FOUR = 0,
  TWELVE = 1,
};

constexpr std::size_t kTimeVerbalizationInlineParts = 11;

// `hours` range [0, kMaxTimeHour].
// `minutes` range [0, 60].
// `seconds` range [0, 60].
absl::StatusOr<
    absl::InlinedVector<PronAndLexAccent, kTimeVerbalizationInlineParts>>
VerbalizeTime(
    int hours, int minutes, std::optional<int> seconds = std::nullopt,
    TimeVerbalizationStyle style = TimeVerbalizationStyle::TWENTY_FOUR,
    PronType pron_type = PronType::kProns);

// Verbalize time zone, such as GMT+11.
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, 6>> VerbalizeUtcOffset(
    const TimeZoneData::UtcOffset& utc_offset, PronType pron_type);

// Verbalize hours. Example:
//   VerbalizeHours(24) => {{"に", 0}, {"じゅー", 0}, {"よ", 1}, {じ, 0}};
absl::InlinedVector<PronAndLexAccent, 4> VerbalizeHours(std::uint32_t hours,
                                                        PronType pron_type);

// Verbalize minutes.
//
// `minutes` must be in the [0, 60] range, otherwise the result is undefined.
//
// Example:
//   VerbalizeMinutes(3) => {{"さん", 0}, {"じゅっ", 0}, {"ぷん", 0}};
absl::InlinedVector<PronAndLexAccent, 4> VerbalizeMinutes0To60(
    std::uint32_t minutes, PronType pron_type);

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_JAPANESE_TIME_VERBALIZATION_H_
