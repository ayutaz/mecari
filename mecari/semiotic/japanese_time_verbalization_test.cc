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

#include <optional>
#include <vector>

#include "absl/status/status_macros.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/testing/readings_matcher.h"
#include "mecari/semiotic/time_zone_data/time_zone_data.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::IsOkAndHolds;
using ::mecari::testing::Readings;
using ::mecari::testing::ReadingsAre;
using ::testing::ElementsAre;

TEST(JapaneseTimeVerbalizationTest, JapaneseVerbalizeHoursTest) {
  EXPECT_THAT(Readings(VerbalizeHours(4, PronType::kProns)),
              ElementsAre("よ", "じ"));
  EXPECT_THAT(Readings(VerbalizeHours(14, PronType::kProns)),
              ElementsAre("じゅー", "よ", "じ"));
  EXPECT_THAT(Readings(VerbalizeHours(24, PronType::kProns)),
              ElementsAre("に", "じゅー", "よ", "じ"));
  EXPECT_THAT(Readings(VerbalizeHours(24, PronType::kReadings)),
              ElementsAre("に", "じゅう", "よ", "じ"));
  EXPECT_THAT(Readings(VerbalizeHours(28, PronType::kProns)),
              ElementsAre("に", "じゅー", "はち", "じ"));
  EXPECT_THAT(Readings(VerbalizeHours(30, PronType::kProns)),
              ElementsAre("さん", "じゅー", "じ"));
}

TEST(JapaneseTimeVerbalizationTest, JapaneseVerbalizeMinutesTest) {
  EXPECT_THAT(Readings(VerbalizeMinutes0To60(3, PronType::kProns)),
              ElementsAre("さん", "ぷん"));
  EXPECT_THAT(Readings(VerbalizeMinutes0To60(4, PronType::kProns)),
              ElementsAre("よん", "ぷん"));
  EXPECT_THAT(Readings(VerbalizeMinutes0To60(10, PronType::kProns)),
              ElementsAre("じゅっ", "ぷん"));
  EXPECT_THAT(Readings(VerbalizeMinutes0To60(20, PronType::kProns)),
              ElementsAre("に", "じゅっ", "ぷん"));
  EXPECT_THAT(Readings(VerbalizeMinutes0To60(14, PronType::kProns)),
              ElementsAre("じゅー", "よん", "ぷん"));
  EXPECT_THAT(Readings(VerbalizeMinutes0To60(14, PronType::kReadings)),
              ElementsAre("じゅう", "よん", "ぷん"));
}

absl::StatusOr<std::vector<absl::string_view>> VerbalizeTimeReadings(
    int hours, int minutes, TimeVerbalizationStyle style) {
  ABSL_ASSIGN_OR_RETURN(const auto verbalization,
                        VerbalizeTime(hours, minutes, std::nullopt, style));
  return Readings(verbalization);
}

absl::StatusOr<std::vector<absl::string_view>> Verbalize24(int hours,
                                                           int minutes) {
  return VerbalizeTimeReadings(hours, minutes,
                               TimeVerbalizationStyle::TWENTY_FOUR);
}

TEST(JapaneseTimeVerbalizationTest, VerbalizeTime24hTest) {
  EXPECT_THAT(Verbalize24(20, 30),
              IsOkAndHolds(
                  ElementsAre("に", "じゅー", "じ", "さん", "じゅっ", "ぷん")));
  EXPECT_THAT(Verbalize24(1, 0), IsOkAndHolds(ElementsAre("いち", "じ")));
  EXPECT_THAT(Verbalize24(2, 15),
              IsOkAndHolds(ElementsAre("に", "じ", "じゅー", "ご", "ふん")));
  EXPECT_THAT(Verbalize24(12, 30),
              IsOkAndHolds(
                  ElementsAre("じゅー", "に", "じ", "さん", "じゅっ", "ぷん")));
  EXPECT_THAT(Verbalize24(13, 45),
              IsOkAndHolds(ElementsAre("じゅー", "さん", "じ", "よん", "じゅー",
                                       "ご", "ふん")));
  EXPECT_THAT(Verbalize24(13, 18),
              IsOkAndHolds(ElementsAre("じゅー", "さん", "じ", "じゅー", "はっ",
                                       "ぷん")));
}

absl::StatusOr<std::vector<absl::string_view>> Verbalize12(int hours,
                                                           int minutes) {
  return VerbalizeTimeReadings(hours, minutes, TimeVerbalizationStyle::TWELVE);
}

TEST(JapaneseTimeVerbalizationTest, VerbalizeTime12hTest) {
  EXPECT_THAT(
      Verbalize12(15, 50),
      IsOkAndHolds(ElementsAre("ごご", "さん", "じ", "ご", "じゅっ", "ぷん")));
  EXPECT_THAT(Verbalize12(23, 50),
              IsOkAndHolds(ElementsAre("ごご", "じゅー", "いち", "じ", "ご",
                                       "じゅっ", "ぷん")));
  EXPECT_THAT(Verbalize12(20, 30),
              IsOkAndHolds(
                  ElementsAre("ごご", "はち", "じ", "さん", "じゅっ", "ぷん")));
  EXPECT_THAT(Verbalize12(1, 0),
              IsOkAndHolds(ElementsAre("ごぜん", "いち", "じ")));
  EXPECT_THAT(
      Verbalize12(2, 15),
      IsOkAndHolds(ElementsAre("ごぜん", "に", "じ", "じゅー", "ご", "ふん")));
  EXPECT_THAT(Verbalize12(12, 30),
              IsOkAndHolds(ElementsAre("ごぜん", "じゅー", "に", "じ", "さん",
                                       "じゅっ", "ぷん")));
  EXPECT_THAT(Verbalize12(13, 45),
              IsOkAndHolds(ElementsAre("ごご", "いち", "じ", "よん", "じゅー",
                                       "ご", "ふん")));
  EXPECT_THAT(
      Verbalize12(15, 50),
      IsOkAndHolds(ElementsAre("ごご", "さん", "じ", "ご", "じゅっ", "ぷん")));
  EXPECT_THAT(Verbalize12(23, 50),
              IsOkAndHolds(ElementsAre("ごご", "じゅー", "いち", "じ", "ご",
                                       "じゅっ", "ぷん")));
}

TEST(VerbalizeUtcOffsetTest, Basic) {
  EXPECT_THAT(VerbalizeUtcOffset(
                  TimeZoneData::UtcOffset{"", /*positive=*/true, /*utc_hour=*/1,
                                          /*utc_minute=*/std::nullopt},
                  PronType::kProns),
              IsOkAndHolds(ReadingsAre({"ぷらす", "いち"})));
}

TEST(VerbalizeUtcOffsetTest, WithMinutes30) {
  EXPECT_THAT(VerbalizeUtcOffset(TimeZoneData::UtcOffset{"", /*positive=*/true,
                                                         /*utc_hour=*/4,
                                                         /*utc_minute=*/30},
                                 PronType::kProns),
              IsOkAndHolds(ReadingsAre({"ぷらす", "よ", "じ", "はん"})));
}

TEST(VerbalizeUtcOffsetTest, WithMinutes45) {
  EXPECT_THAT(VerbalizeUtcOffset(TimeZoneData::UtcOffset{"", /*positive=*/true,
                                                         /*utc_hour=*/2,
                                                         /*utc_minute=*/45},
                                 PronType::kProns),
              IsOkAndHolds(ReadingsAre(
                  {"ぷらす", "に", "じ", "よん", "じゅー", "ご", "ふん"})));
  EXPECT_THAT(VerbalizeUtcOffset(TimeZoneData::UtcOffset{"", /*positive=*/true,
                                                         /*utc_hour=*/2,
                                                         /*utc_minute=*/45},
                                 PronType::kReadings),
              IsOkAndHolds(ReadingsAre(
                  {"ぷらす", "に", "じ", "よん", "じゅう", "ご", "ふん"})));
}

}  // namespace
}  // namespace mecari
