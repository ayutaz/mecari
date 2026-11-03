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

#include "mecari/semiotic/japanese_date_verbalization.h"

#include <cstdint>
#include <iterator>
#include <utility>

#include "absl/algorithm/container.h"
#include "absl/container/inlined_vector.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "gloop/util/status/ret_check.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_number_verbalization.h"

namespace mecari {

namespace {

// `month` must in the [1, 12] interval.
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxMonthWords - 1>>
VerbalizeMonthNumberUnsafe(std::uint32_t month, PronType pron_type) {
  absl::InlinedVector<PronAndLexAccent, kMaxMonthWords - 1> result;
  if (month == 4) {
    constexpr PronAndLexAccent kMonthFour = {"し", 0, "四"};
    result.push_back(kMonthFour);
  } else if (month == 7) {
    constexpr PronAndLexAccent kMonthSeven = {"しち", 0, "七"};
    result.push_back(kMonthSeven);
  } else if (month == 9) {
    constexpr PronAndLexAccent kMonthNine = {"く", 1, "九"};
    result.push_back(kMonthNine);
  } else {
    ABSL_ASSIGN_OR_RETURN(auto cardinal, VerbalizeCardinal(month, pron_type));
    absl::c_move(std::move(cardinal), std::back_inserter(result));
  }
  return result;
}

// `day` must be in the [1, 31] interval.
absl::InlinedVector<PronAndLexAccent, kMaxDayWords> VerbalizeMonthDayUnsafe(
    std::uint32_t day, PronType pron_type) {
  constexpr PronAndLexAccent kDayPronKa = {"か", 0, "日"};
  constexpr PronAndLexAccent kDayPronNichi = {"にち", 0, "日"};
  switch (day) {
    case 1:
      return {{"ついたち", 4, "一日"}};
    case 2:
      return {{"ふつ", 1, "二"}, kDayPronKa};
    case 3:
      return {{"みっ", 0, "三"}, kDayPronKa};
    case 4:
      return {{"よっ", 0, "四"}, kDayPronKa};
    case 5:
      return {{"いつ", 0, "五"}, kDayPronKa};
    case 6:
      return {{"むい", 0, "六"}, kDayPronKa};
    case 7:
      return {{"なの", 0, "七"}, kDayPronKa};
    case 8:
      return {{pron_type != PronType::kReadings ? "よー" : "よう", 0, "八"},
              kDayPronKa};
    case 9:
      return {{"ここの", 0, "九"}, kDayPronKa};
    case 10:
      return {{pron_type != PronType::kReadings ? "とー" : "とう", 0, "十"},
              kDayPronKa};
    case 11:
      return {{pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"いち", 0, "一"},
              kDayPronNichi};
    case 12:
      return {{pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"に", 0, "二"},
              kDayPronNichi};
    case 13:
      return {{pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"さん", 0, "三"},
              kDayPronNichi};
    case 14:
      return {{pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"よっ", 0, "四"},
              kDayPronKa};
    case 15:
      return {{pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"ご", 0, "五"},
              kDayPronNichi};
    case 16:
      return {{pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"ろく", 0, "六"},
              kDayPronNichi};
    case 17:
      return {{pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"しち", 0, "七"},
              kDayPronNichi};
    case 18:
      return {{pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"はち", 0, "八"},
              kDayPronNichi};
    case 19:
      return {{pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"く", 0, "九"},
              kDayPronNichi};
    case 20:
      return {{"はつか", 0, "二十日"}};
    case 21:
      return {{"に", 0, "二"},
              {pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"いち", 0, "一"},
              kDayPronNichi};
    case 22:
      return {{"に", 0, "二"},
              {pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"に", 0, "二"},
              kDayPronNichi};
    case 23:
      return {{"に", 0, "二"},
              {pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"さん", 0, "三"},
              kDayPronNichi};
    case 24:
      return {{"に", 0, "二"},
              {pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"よっ", 0, "四"},
              kDayPronKa};
    case 25:
      return {{"に", 0, "二"},
              {pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"ご", 0, "五"},
              kDayPronNichi};
    case 26:
      return {{"に", 0, "二"},
              {pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"ろく", 0, "六"},
              kDayPronNichi};
    case 27:
      return {{"に", 0, "二"},
              {pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"しち", 0, "七"},
              kDayPronNichi};
    case 28:
      return {{"に", 0, "二"},
              {pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"はち", 0, "八"},
              kDayPronNichi};
    case 29:
      return {{"に", 0, "二"},
              {pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"く", 0, "九"},
              kDayPronNichi};
    case 30:
      return {{"さん", 0, "三"},
              {pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              kDayPronNichi};
    case 31:
      return {{"さん", 0, "三"},
              {pron_type != PronType::kReadings ? "じゅー" : "じゅう", 0, "十"},
              {"いち", 0, "一"},
              kDayPronNichi};
    default:
      return {};
  }
}

absl::InlinedVector<PronAndLexAccent, kMaxRegnalWords> VerbalizeRegnalEraUnsafe(
    RegnalEra regnal_era, PronType pron_type) {
  switch (regnal_era) {
    case RegnalEra::MEIJI:
      return {{pron_type == PronType::kProns ? "めーじ" : "めいじ", 1, "明治"}};
    case RegnalEra::TAISHO:
      return {{pron_type != PronType::kReadings ? "たいしょー" : "たいしょう",
               0, "大正"}};
    case RegnalEra::SHOWA:
      return {{pron_type != PronType::kReadings ? "しょーわ" : "しょうわ", 0,
               "昭和"}};
    case RegnalEra::HEISEI:
      return {
          {pron_type == PronType::kProns ? "へーせー" : "へいせい", 1, "平成"}};
    case RegnalEra::REIWA:
      return {{pron_type == PronType::kProns ? "れーわ" : "れいわ", 1, "令和"}};
    case RegnalEra::NONE:
      return {};
  }
}

}  // namespace

absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxMonthWords - 1>>
VerbalizeMonthNumber(std::uint32_t month, PronType pron_type) {
  RET_CHECK_GE(month, 1);
  RET_CHECK_LE(month, 12);
  return VerbalizeMonthNumberUnsafe(month, pron_type);
}

absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxMonthWords>>
VerbalizeMonth(std::uint32_t month, PronType pron_type) {
  absl::InlinedVector<PronAndLexAccent, kMaxMonthWords> result;
  ABSL_ASSIGN_OR_RETURN(auto month_num, VerbalizeMonthNumber(month, pron_type));
  absl::c_move(std::move(month_num), std::back_inserter(result));
  result.push_back(kMonthPron);
  return result;
}

absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxDayWords>>
VerbalizeMonthDay(std::uint32_t day, PronType pron_type) {
  RET_CHECK_GE(day, 1);
  RET_CHECK_LE(day, 31);
  return VerbalizeMonthDayUnsafe(day, pron_type);
}

absl::StatusOr<
    absl::InlinedVector<PronAndLexAccent, kMaxDayWords + kMaxMonthWords>>
VerbalizeMonthAndDay(std::uint32_t month, std::uint32_t day,
                     PronType pron_type) {
  ABSL_ASSIGN_OR_RETURN(auto month_verbalization,
                        VerbalizeMonth(month, pron_type));
  absl::InlinedVector<PronAndLexAccent, kMaxDayWords + kMaxMonthWords> result;
  absl::c_move(std::move(month_verbalization), std::back_inserter(result));
  ABSL_ASSIGN_OR_RETURN(auto day_verbalization,
                        VerbalizeMonthDay(day, pron_type));
  absl::c_move(std::move(day_verbalization), std::back_inserter(result));
  return result;
}

absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxYearWords>>
VerbalizeYear(std::uint32_t year, PronType pron_type) {
  absl::InlinedVector<PronAndLexAccent, kMaxYearWords> result;
  ABSL_ASSIGN_OR_RETURN(auto cardinal, VerbalizeCardinal(year, pron_type));
  absl::c_move(std::move(cardinal), std::back_inserter(result));
  if (result.back().pron == "よん") result.back() = {"よ", 1};
  constexpr PronAndLexAccent kYearPron = {"ねん", 0, "年"};
  result.push_back(kYearPron);
  return result;
}

absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxRegnalWords>>
VerbalizeRegnalEra(RegnalEra regnal_era, PronType pron_type) {
  if (regnal_era == RegnalEra::NONE) {
    return absl::InvalidArgumentError("Invalid regnal era.");
  }
  return VerbalizeRegnalEraUnsafe(regnal_era, pron_type);
}

absl::StatusOr<
    absl::InlinedVector<PronAndLexAccent, kMaxYearWords + kMaxMonthWords>>
VerbalizeYearAndMonth(std::uint32_t year, std::uint32_t month,
                      PronType pron_type) {
  absl::InlinedVector<PronAndLexAccent, kMaxYearWords + kMaxMonthWords> result;
  ABSL_ASSIGN_OR_RETURN(auto year_verbalization,
                        VerbalizeYear(year, pron_type));
  absl::c_move(std::move(year_verbalization), std::back_inserter(result));
  ABSL_ASSIGN_OR_RETURN(auto month_verbalization,
                        VerbalizeMonth(month, pron_type));
  absl::c_move(std::move(month_verbalization), std::back_inserter(result));
  return result;
}

absl::StatusOr<absl::InlinedVector<
    PronAndLexAccent, kMaxDayWords + kMaxMonthWords + kMaxYearWords>>
VerbalizeDate(std::uint32_t year, std::uint32_t month, std::uint32_t day,
              PronType pron_type) {
  absl::InlinedVector<PronAndLexAccent,
                      kMaxDayWords + kMaxMonthWords + kMaxYearWords>
      result;
  ABSL_ASSIGN_OR_RETURN(auto year_verbalization,
                        VerbalizeYear(year, pron_type));
  absl::c_move(std::move(year_verbalization), std::back_inserter(result));
  ABSL_ASSIGN_OR_RETURN(auto month_verbalization,
                        VerbalizeMonth(month, pron_type));
  absl::c_move(std::move(month_verbalization), std::back_inserter(result));
  ABSL_ASSIGN_OR_RETURN(auto day_verbalization,
                        VerbalizeMonthDay(day, pron_type));
  absl::c_move(std::move(day_verbalization), std::back_inserter(result));
  return result;
}

RegnalEra ParseRegnalEraLatin(char32_t regnal_era) {
  // clang-format off
  switch (regnal_era) {
    case U'm':
    case U'M': return RegnalEra::MEIJI;
    case U't':
    case U'T': return RegnalEra::TAISHO;
    case U's':
    case U'S': return RegnalEra::SHOWA;
    case U'h':
    case U'H': return RegnalEra::HEISEI;
    case U'r':
    case U'R': return RegnalEra::REIWA;
    default: return RegnalEra::NONE;
  }
  // clang-format on
}

RegnalEra ParseRegnalEraJapanese(char32_t regnal_era) {
  // clang-format off
  switch (regnal_era) {
    case U'明': return RegnalEra::MEIJI;
    case U'大': return RegnalEra::TAISHO;
    case U'昭': return RegnalEra::SHOWA;
    case U'平': return RegnalEra::HEISEI;
    case U'令': return RegnalEra::REIWA;
    default: return RegnalEra::NONE;
  }
  // clang-format on
}

absl::StatusOr<
    absl::InlinedVector<PronAndLexAccent, kMaxDayWords + kMaxMonthWords +
                                              kMaxYearWords + kMaxRegnalWords>>
VerbalizeRegnalDate(RegnalEra regnal_era, std::uint32_t year,
                    std::uint32_t month, std::uint32_t day,
                    PronType pron_type) {
  absl::InlinedVector<PronAndLexAccent, kMaxDayWords + kMaxMonthWords +
                                            kMaxYearWords + kMaxRegnalWords>
      result;
  ABSL_ASSIGN_OR_RETURN(auto regnal_year_verbalization,
                        VerbalizeRegnalEra(regnal_era, pron_type));
  absl::c_move(std::move(regnal_year_verbalization),
               std::back_inserter(result));
  ABSL_ASSIGN_OR_RETURN(auto date_verbalization,
                        VerbalizeDate(year, month, day, pron_type));
  absl::c_move(std::move(date_verbalization), std::back_inserter(result));
  return result;
}

}  // namespace mecari
