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

#include "mecari/semiotic/japanese_time_verbalization.h"

#include <cstdint>
#include <iterator>
#include <optional>

#include "absl/algorithm/container.h"
#include "absl/container/inlined_vector.h"
#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "gloop/util/gtl/value_or_die.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_ascii_verbalization.h"
#include "mecari/semiotic/japanese_number_verbalization.h"
#include "mecari/semiotic/time_zone_data/time_zone_data.h"

namespace mecari {

namespace {

constexpr PronAndLexAccent kHalfPron = {"はん", 1, "半"};

absl::InlinedVector<PronAndLexAccent, 3> VerbalizeHoursNum(std::uint32_t hours,
                                                           PronType pron_type) {
  if (hours == 0)
    return {pron_type == PronType::kProns ? kZeroRei : kZeroReiReading};
  auto verbalization = gtl::ValueOrDie(VerbalizeCardinal(hours, pron_type));
  switch (hours % 10) {
    case 4:
      verbalization.back() = {"よ", 0, "四"};
      break;
    case 7:
      verbalization.back() = kSevenShichi;
      break;
    case 9:
      verbalization.back() = {"く", 0, "九"};
      break;
  }
  return {verbalization.begin(), verbalization.end()};
}

}  // namespace

absl::InlinedVector<PronAndLexAccent, 4> VerbalizeHours(std::uint32_t hours,
                                                        PronType pron_type) {
  absl::InlinedVector<PronAndLexAccent, 4> result;
  for (const auto& word : VerbalizeHoursNum(hours, pron_type))
    result.push_back(word);
  constexpr PronAndLexAccent kHoursJi = {"じ", 0, "時"};
  result.push_back(kHoursJi);
  return result;
}

absl::InlinedVector<PronAndLexAccent, 4> VerbalizeMinutes0To60(
    std::uint32_t minutes, PronType pron_type) {
  constexpr PronAndLexAccent kFun = {"ふん", 0, "分"};
  constexpr PronAndLexAccent kPun = {"ぷん", 0, "分"};
  absl::InlinedVector<PronAndLexAccent, 4> result;
  if (minutes == 0)
    return {pron_type == PronType::kProns ? kZeroRei : kZeroReiReading, kFun};
  const int first_digit = minutes / 10;
  const int last_digit = minutes % 10;
  if (minutes >= 10) {
    if (first_digit != 1) {
      result.push_back(GetNativeDigitPron(first_digit, pron_type));
    }
    if (last_digit == 0) {
      result.push_back({"じゅっ", 0, "十"});
      result.push_back(kPun);
      return result;
    } else {
      result.push_back(pron_type != PronType::kReadings ? kTen : kTenReading);
    }
  }
  switch (last_digit) {
    case 1:
      result.push_back({"いっ", 1, "一"});
      result.push_back(kPun);
      break;
    case 3:
    case 4:
      result.push_back(GetNativeDigitPron(last_digit, pron_type));
      result.push_back(kPun);
      break;
    case 6:
      result.push_back({"ろっ", 1, "六"});
      result.push_back(kPun);
      break;
    case 8:
      result.push_back({"はっ", 1, "八"});
      result.push_back(kPun);
      break;
    default:
      result.push_back(GetNativeDigitPron(last_digit, pron_type));
      result.push_back(kFun);
      break;
  }
  return result;
}

absl::StatusOr<
    absl::InlinedVector<PronAndLexAccent, kTimeVerbalizationInlineParts>>
VerbalizeTime(int hours, int minutes, std::optional<int> seconds,
              TimeVerbalizationStyle style, PronType pron_type) {
  if (hours < 0 || hours > kMaxTimeHour) {
    return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
           << "`hours` must be in [0, 32], got " << hours;
  }
  if (minutes < 0 || minutes > 60) {
    return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
           << "`minutes` must be in [0, 60], got " << minutes;
  }
  if (seconds.has_value() && (*seconds < 0 || *seconds > 60)) {
    return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
           << "`seconds` must be in [0, 60], got " << *seconds;
  }

  absl::InlinedVector<PronAndLexAccent, kTimeVerbalizationInlineParts> result;

  if (style == TimeVerbalizationStyle::TWELVE) {
    hours %= 24;
    result.push_back(hours < 13 ? kPeriodAM : kPeriodPM);
    if (hours == 0) {
      hours = 12;
    } else if (hours > 12) {
      hours = hours - 12;
    }
  }

  for (const auto& word : VerbalizeHours(hours, pron_type))
    result.push_back(word);
  if (minutes > 0) {
    for (const auto& word : VerbalizeMinutes0To60(minutes, pron_type))
      result.push_back(word);
  }

  if (seconds.has_value()) {
    ABSL_ASSIGN_OR_RETURN(const auto words,
                          VerbalizeCardinal(*seconds, pron_type));
    for (const auto& word : words) result.push_back(word);
    result.push_back(PronAndLexAccent{
        pron_type != PronType::kReadings ? "びょー" : "びょう", 1, "秒"});
  }
  return result;
}

absl::StatusOr<absl::InlinedVector<PronAndLexAccent, 6>> VerbalizeUtcOffset(
    const TimeZoneData::UtcOffset& utc_offset, PronType pron_type) {
  absl::InlinedVector<PronAndLexAccent, 6> result;
  result.push_back(utc_offset.positive ? kPlusPron : kMinusPron);

  const bool verbalize_minutes =
      utc_offset.utc_minute.has_value() && *utc_offset.utc_minute != 0;
  if (verbalize_minutes) {
    const auto hours = VerbalizeHours(utc_offset.utc_hour, pron_type);
    absl::c_copy(hours, std::back_inserter(result));
    if (utc_offset.utc_minute == 30) {
      result.push_back(kHalfPron);
    } else if (*utc_offset.utc_minute < 60) {
      const auto minutes =
          VerbalizeMinutes0To60(*utc_offset.utc_minute, pron_type);
      absl::c_copy(minutes, std::back_inserter(result));
    }
  } else {
    ABSL_ASSIGN_OR_RETURN(const auto words,
                          VerbalizeCardinal(utc_offset.utc_hour, pron_type));
    absl::c_copy(words, std::back_inserter(result));
  }

  return result;
}

}  // namespace mecari
