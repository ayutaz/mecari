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

#include <vector>

#include "absl/status/status_macros.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/pron_type.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::IsOkAndHolds;
using ::testing::ElementsAre;
using ::testing::Test;

template <typename C>
std::vector<absl::string_view> Readings(const C& verbalization) {
  std::vector<absl::string_view> result;
  result.reserve(verbalization.size());
  for (const auto& part : verbalization) {
    result.push_back(part.pron);
  }
  return result;
}

absl::StatusOr<std::vector<absl::string_view>> VerbalizeFractionReadings(
    absl::string_view int_part, absl::string_view numerator,
    absl::string_view denominator, PronType pron_type = PronType::kProns) {
  ABSL_ASSIGN_OR_RETURN(
      const auto verbalization,
      VerbalizeFraction(int_part, numerator, denominator, pron_type));
  return Readings(verbalization);
}

// NOLINTNEXTLINE(google-readability-function-size)
TEST(JapaneseFractionVerbalizationTest, DoesFoo) {
  EXPECT_THAT(VerbalizeFractionReadings("", "0", "0"),
              IsOkAndHolds(ElementsAre("ぜろ", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(VerbalizeFractionReadings("", "1", "0"),
              IsOkAndHolds(ElementsAre("ぜろ", "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "2", "0"),
              IsOkAndHolds(ElementsAre("ぜろ", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("", "3", "0"),
              IsOkAndHolds(ElementsAre("ぜろ", "ぶん", "の", "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "4", "0"),
              IsOkAndHolds(ElementsAre("ぜろ", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "5", "0"),
              IsOkAndHolds(ElementsAre("ぜろ", "ぶん", "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("", "6", "0"),
              IsOkAndHolds(ElementsAre("ぜろ", "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("", "7", "0"),
              IsOkAndHolds(ElementsAre("ぜろ", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("", "8", "0"),
              IsOkAndHolds(ElementsAre("ぜろ", "ぶん", "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "9", "0"),
              IsOkAndHolds(ElementsAre("ぜろ", "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("", "0", "1"),
              IsOkAndHolds(ElementsAre("いち", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(VerbalizeFractionReadings("", "1", "1"),
              IsOkAndHolds(ElementsAre("いち", "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "2", "1"),
              IsOkAndHolds(ElementsAre("いち", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("", "3", "1"),
              IsOkAndHolds(ElementsAre("いち", "ぶん", "の", "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "4", "1"),
              IsOkAndHolds(ElementsAre("いち", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "5", "1"),
              IsOkAndHolds(ElementsAre("いち", "ぶん", "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("", "6", "1"),
              IsOkAndHolds(ElementsAre("いち", "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("", "7", "1"),
              IsOkAndHolds(ElementsAre("いち", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("", "8", "1"),
              IsOkAndHolds(ElementsAre("いち", "ぶん", "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "9", "1"),
              IsOkAndHolds(ElementsAre("いち", "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("", "0", "2"),
              IsOkAndHolds(ElementsAre("に", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(VerbalizeFractionReadings("", "1", "2"),
              IsOkAndHolds(ElementsAre("に", "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "2", "2"),
              IsOkAndHolds(ElementsAre("に", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("", "3", "2"),
              IsOkAndHolds(ElementsAre("に", "ぶん", "の", "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "4", "2"),
              IsOkAndHolds(ElementsAre("に", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "5", "2"),
              IsOkAndHolds(ElementsAre("に", "ぶん", "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("", "6", "2"),
              IsOkAndHolds(ElementsAre("に", "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("", "7", "2"),
              IsOkAndHolds(ElementsAre("に", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("", "8", "2"),
              IsOkAndHolds(ElementsAre("に", "ぶん", "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "9", "2"),
              IsOkAndHolds(ElementsAre("に", "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("", "9", "2", PronType::kReadings),
              IsOkAndHolds(ElementsAre("に", "ぶん", "の", "きゅう")));
  EXPECT_THAT(VerbalizeFractionReadings("", "0", "3"),
              IsOkAndHolds(ElementsAre("さん", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(VerbalizeFractionReadings("", "1", "3"),
              IsOkAndHolds(ElementsAre("さん", "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "2", "3"),
              IsOkAndHolds(ElementsAre("さん", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("", "3", "3"),
              IsOkAndHolds(ElementsAre("さん", "ぶん", "の", "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "4", "3"),
              IsOkAndHolds(ElementsAre("さん", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "5", "3"),
              IsOkAndHolds(ElementsAre("さん", "ぶん", "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("", "6", "3"),
              IsOkAndHolds(ElementsAre("さん", "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("", "7", "3"),
              IsOkAndHolds(ElementsAre("さん", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("", "8", "3"),
              IsOkAndHolds(ElementsAre("さん", "ぶん", "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "9", "3"),
              IsOkAndHolds(ElementsAre("さん", "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("", "0", "4"),
              IsOkAndHolds(ElementsAre("よん", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(VerbalizeFractionReadings("", "1", "4"),
              IsOkAndHolds(ElementsAre("よん", "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "2", "4"),
              IsOkAndHolds(ElementsAre("よん", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("", "3", "4"),
              IsOkAndHolds(ElementsAre("よん", "ぶん", "の", "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "4", "4"),
              IsOkAndHolds(ElementsAre("よん", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "5", "4"),
              IsOkAndHolds(ElementsAre("よん", "ぶん", "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("", "6", "4"),
              IsOkAndHolds(ElementsAre("よん", "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("", "7", "4"),
              IsOkAndHolds(ElementsAre("よん", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("", "8", "4"),
              IsOkAndHolds(ElementsAre("よん", "ぶん", "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "9", "4"),
              IsOkAndHolds(ElementsAre("よん", "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("", "0", "5"),
              IsOkAndHolds(ElementsAre("ご", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(VerbalizeFractionReadings("", "1", "5"),
              IsOkAndHolds(ElementsAre("ご", "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "2", "5"),
              IsOkAndHolds(ElementsAre("ご", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("", "3", "5"),
              IsOkAndHolds(ElementsAre("ご", "ぶん", "の", "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "4", "5"),
              IsOkAndHolds(ElementsAre("ご", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "5", "5"),
              IsOkAndHolds(ElementsAre("ご", "ぶん", "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("", "6", "5"),
              IsOkAndHolds(ElementsAre("ご", "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("", "7", "5"),
              IsOkAndHolds(ElementsAre("ご", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("", "8", "5"),
              IsOkAndHolds(ElementsAre("ご", "ぶん", "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "9", "5"),
              IsOkAndHolds(ElementsAre("ご", "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("", "0", "6"),
              IsOkAndHolds(ElementsAre("ろく", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(VerbalizeFractionReadings("", "1", "6"),
              IsOkAndHolds(ElementsAre("ろく", "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "2", "6"),
              IsOkAndHolds(ElementsAre("ろく", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("", "3", "6"),
              IsOkAndHolds(ElementsAre("ろく", "ぶん", "の", "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "4", "6"),
              IsOkAndHolds(ElementsAre("ろく", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "5", "6"),
              IsOkAndHolds(ElementsAre("ろく", "ぶん", "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("", "6", "6"),
              IsOkAndHolds(ElementsAre("ろく", "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("", "7", "6"),
              IsOkAndHolds(ElementsAre("ろく", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("", "8", "6"),
              IsOkAndHolds(ElementsAre("ろく", "ぶん", "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "9", "6"),
              IsOkAndHolds(ElementsAre("ろく", "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("", "0", "7"),
              IsOkAndHolds(ElementsAre("なな", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(VerbalizeFractionReadings("", "1", "7"),
              IsOkAndHolds(ElementsAre("なな", "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "2", "7"),
              IsOkAndHolds(ElementsAre("なな", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("", "3", "7"),
              IsOkAndHolds(ElementsAre("なな", "ぶん", "の", "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "4", "7"),
              IsOkAndHolds(ElementsAre("なな", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "5", "7"),
              IsOkAndHolds(ElementsAre("なな", "ぶん", "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("", "6", "7"),
              IsOkAndHolds(ElementsAre("なな", "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("", "7", "7"),
              IsOkAndHolds(ElementsAre("なな", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("", "8", "7"),
              IsOkAndHolds(ElementsAre("なな", "ぶん", "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "9", "7"),
              IsOkAndHolds(ElementsAre("なな", "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("", "0", "8"),
              IsOkAndHolds(ElementsAre("はち", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(VerbalizeFractionReadings("", "1", "8"),
              IsOkAndHolds(ElementsAre("はち", "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "2", "8"),
              IsOkAndHolds(ElementsAre("はち", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("", "3", "8"),
              IsOkAndHolds(ElementsAre("はち", "ぶん", "の", "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "4", "8"),
              IsOkAndHolds(ElementsAre("はち", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "5", "8"),
              IsOkAndHolds(ElementsAre("はち", "ぶん", "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("", "6", "8"),
              IsOkAndHolds(ElementsAre("はち", "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("", "7", "8"),
              IsOkAndHolds(ElementsAre("はち", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("", "8", "8"),
              IsOkAndHolds(ElementsAre("はち", "ぶん", "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "9", "8"),
              IsOkAndHolds(ElementsAre("はち", "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("", "0", "9"),
              IsOkAndHolds(ElementsAre("きゅー", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(VerbalizeFractionReadings("", "1", "9"),
              IsOkAndHolds(ElementsAre("きゅー", "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "2", "9"),
              IsOkAndHolds(ElementsAre("きゅー", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("", "3", "9"),
              IsOkAndHolds(ElementsAre("きゅー", "ぶん", "の", "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "4", "9"),
              IsOkAndHolds(ElementsAre("きゅー", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("", "5", "9"),
              IsOkAndHolds(ElementsAre("きゅー", "ぶん", "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("", "6", "9"),
              IsOkAndHolds(ElementsAre("きゅー", "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("", "7", "9"),
              IsOkAndHolds(ElementsAre("きゅー", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("", "8", "9"),
              IsOkAndHolds(ElementsAre("きゅー", "ぶん", "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("", "9", "9"),
              IsOkAndHolds(ElementsAre("きゅー", "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("108", "7", "0"),
              IsOkAndHolds(ElementsAre("ひゃく", "はち", "と", "ぜろ", "ぶん",
                                       "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("108", "2", "2"),
              IsOkAndHolds(ElementsAre("ひゃく", "はち", "と", "に", "ぶん",
                                       "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("108", "9", "4"),
              IsOkAndHolds(ElementsAre("ひゃく", "はち", "と", "よん", "ぶん",
                                       "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("108", "4", "6"),
              IsOkAndHolds(ElementsAre("ひゃく", "はち", "と", "ろく", "ぶん",
                                       "の", "よん")));
  EXPECT_THAT(
      VerbalizeFractionReadings("10", "8", "1"),
      IsOkAndHolds(ElementsAre("じゅー", "と", "いち", "ぶん", "の", "はち")));
  EXPECT_THAT(
      VerbalizeFractionReadings("10", "3", "3"),
      IsOkAndHolds(ElementsAre("じゅー", "と", "さん", "ぶん", "の", "さん")));
  EXPECT_THAT(
      VerbalizeFractionReadings("10", "5", "7"),
      IsOkAndHolds(ElementsAre("じゅー", "と", "なな", "ぶん", "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("10", "0", "9"),
              IsOkAndHolds(
                  ElementsAre("じゅー", "と", "きゅー", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(VerbalizeFractionReadings("119", "7", "1"),
              IsOkAndHolds(ElementsAre("ひゃく", "じゅー", "きゅー", "と",
                                       "いち", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("119", "2", "3"),
              IsOkAndHolds(ElementsAre("ひゃく", "じゅー", "きゅー", "と",
                                       "さん", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("119", "9", "5"),
              IsOkAndHolds(ElementsAre("ひゃく", "じゅー", "きゅー", "と", "ご",
                                       "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("119", "4", "7"),
              IsOkAndHolds(ElementsAre("ひゃく", "じゅー", "きゅー", "と",
                                       "なな", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("11", "1", "0"),
              IsOkAndHolds(ElementsAre("じゅー", "いち", "と", "ぜろ", "ぶん",
                                       "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("11", "8", "2"),
              IsOkAndHolds(ElementsAre("じゅー", "いち", "と", "に", "ぶん",
                                       "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("11", "3", "4"),
              IsOkAndHolds(ElementsAre("じゅー", "いち", "と", "よん", "ぶん",
                                       "の", "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("11", "5", "8"),
              IsOkAndHolds(ElementsAre("じゅー", "いち", "と", "はち", "ぶん",
                                       "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("12", "1", "1"),
              IsOkAndHolds(ElementsAre("じゅー", "に", "と", "いち", "ぶん",
                                       "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("12", "8", "3"),
              IsOkAndHolds(ElementsAre("じゅー", "に", "と", "さん", "ぶん",
                                       "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("12", "3", "5"),
              IsOkAndHolds(ElementsAre("じゅー", "に", "と", "ご", "ぶん", "の",
                                       "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("12", "5", "9"),
              IsOkAndHolds(ElementsAre("じゅー", "に", "と", "きゅー", "ぶん",
                                       "の", "ご")));
  EXPECT_THAT(VerbalizeFractionReadings("13", "6", "0"),
              IsOkAndHolds(ElementsAre("じゅー", "さん", "と", "ぜろ", "ぶん",
                                       "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("13", "1", "2"),
              IsOkAndHolds(ElementsAre("じゅー", "さん", "と", "に", "ぶん",
                                       "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("13", "8", "4"),
              IsOkAndHolds(ElementsAre("じゅー", "さん", "と", "よん", "ぶん",
                                       "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("13", "3", "6"),
              IsOkAndHolds(ElementsAre("じゅー", "さん", "と", "ろく", "ぶん",
                                       "の", "さん")));
  EXPECT_THAT(VerbalizeFractionReadings("14", "6", "1"),
              IsOkAndHolds(ElementsAre("じゅー", "よん", "と", "いち", "ぶん",
                                       "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("14", "1", "3"),
              IsOkAndHolds(ElementsAre("じゅー", "よん", "と", "さん", "ぶん",
                                       "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("14", "8", "5"),
              IsOkAndHolds(ElementsAre("じゅー", "よん", "と", "ご", "ぶん",
                                       "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("14", "3", "7"),
              IsOkAndHolds(ElementsAre("じゅー", "よん", "と", "なな", "ぶん",
                                       "の", "さん")));
  EXPECT_THAT(
      VerbalizeFractionReadings("1", "0", "0"),
      IsOkAndHolds(ElementsAre("いち", "と", "ぜろ", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(
      VerbalizeFractionReadings("1", "7", "2"),
      IsOkAndHolds(ElementsAre("いち", "と", "に", "ぶん", "の", "なな")));
  EXPECT_THAT(
      VerbalizeFractionReadings("1", "2", "4"),
      IsOkAndHolds(ElementsAre("いち", "と", "よん", "ぶん", "の", "に")));
  EXPECT_THAT(
      VerbalizeFractionReadings("1", "9", "6"),
      IsOkAndHolds(ElementsAre("いち", "と", "ろく", "ぶん", "の", "きゅー")));
  EXPECT_THAT(
      VerbalizeFractionReadings("1", "4", "8"),
      IsOkAndHolds(ElementsAre("いち", "と", "はち", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("20", "6", "2"),
              IsOkAndHolds(ElementsAre("に", "じゅー", "と", "に", "ぶん", "の",
                                       "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("20", "1", "4"),
              IsOkAndHolds(ElementsAre("に", "じゅー", "と", "よん", "ぶん",
                                       "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("20", "8", "6"),
              IsOkAndHolds(ElementsAre("に", "じゅー", "と", "ろく", "ぶん",
                                       "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("20", "3", "8"),
              IsOkAndHolds(ElementsAre("に", "じゅー", "と", "はち", "ぶん",
                                       "の", "さん")));
  EXPECT_THAT(
      VerbalizeFractionReadings("2", "0", "1"),
      IsOkAndHolds(ElementsAre("に", "と", "いち", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(
      VerbalizeFractionReadings("2", "7", "3"),
      IsOkAndHolds(ElementsAre("に", "と", "さん", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("2", "2", "5"),
              IsOkAndHolds(ElementsAre("に", "と", "ご", "ぶん", "の", "に")));
  EXPECT_THAT(
      VerbalizeFractionReadings("2", "9", "7"),
      IsOkAndHolds(ElementsAre("に", "と", "なな", "ぶん", "の", "きゅー")));
  EXPECT_THAT(
      VerbalizeFractionReadings("2", "4", "9"),
      IsOkAndHolds(ElementsAre("に", "と", "きゅー", "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("31", "6", "3"),
              IsOkAndHolds(ElementsAre("さん", "じゅー", "いち", "と", "さん",
                                       "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("31", "1", "5"),
              IsOkAndHolds(ElementsAre("さん", "じゅー", "いち", "と", "ご",
                                       "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("31", "8", "7"),
              IsOkAndHolds(ElementsAre("さん", "じゅー", "いち", "と", "なな",
                                       "ぶん", "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("31", "3", "9"),
              IsOkAndHolds(ElementsAre("さん", "じゅー", "いち", "と", "きゅー",
                                       "ぶん", "の", "さん")));
  EXPECT_THAT(
      VerbalizeFractionReadings("3", "5", "0"),
      IsOkAndHolds(ElementsAre("さん", "と", "ぜろ", "ぶん", "の", "ご")));
  EXPECT_THAT(
      VerbalizeFractionReadings("3", "0", "2"),
      IsOkAndHolds(ElementsAre("さん", "と", "に", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(
      VerbalizeFractionReadings("3", "7", "4"),
      IsOkAndHolds(ElementsAre("さん", "と", "よん", "ぶん", "の", "なな")));
  EXPECT_THAT(
      VerbalizeFractionReadings("3", "2", "6"),
      IsOkAndHolds(ElementsAre("さん", "と", "ろく", "ぶん", "の", "に")));
  EXPECT_THAT(
      VerbalizeFractionReadings("3", "9", "8"),
      IsOkAndHolds(ElementsAre("さん", "と", "はち", "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("42", "4", "0"),
              IsOkAndHolds(ElementsAre("よん", "じゅー", "に", "と", "ぜろ",
                                       "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("42", "6", "4"),
              IsOkAndHolds(ElementsAre("よん", "じゅー", "に", "と", "よん",
                                       "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("42", "1", "6"),
              IsOkAndHolds(ElementsAre("よん", "じゅー", "に", "と", "ろく",
                                       "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("42", "8", "8"),
              IsOkAndHolds(ElementsAre("よん", "じゅー", "に", "と", "はち",
                                       "ぶん", "の", "はち")));
  EXPECT_THAT(
      VerbalizeFractionReadings("4", "5", "1"),
      IsOkAndHolds(ElementsAre("よん", "と", "いち", "ぶん", "の", "ご")));
  EXPECT_THAT(
      VerbalizeFractionReadings("4", "0", "3"),
      IsOkAndHolds(ElementsAre("よん", "と", "さん", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(
      VerbalizeFractionReadings("4", "7", "5"),
      IsOkAndHolds(ElementsAre("よん", "と", "ご", "ぶん", "の", "なな")));
  EXPECT_THAT(
      VerbalizeFractionReadings("4", "2", "7"),
      IsOkAndHolds(ElementsAre("よん", "と", "なな", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("4", "9", "9"),
              IsOkAndHolds(
                  ElementsAre("よん", "と", "きゅー", "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("53", "4", "1"),
              IsOkAndHolds(ElementsAre("ご", "じゅー", "さん", "と", "いち",
                                       "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("53", "6", "5"),
              IsOkAndHolds(ElementsAre("ご", "じゅー", "さん", "と", "ご",
                                       "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("53", "1", "7"),
              IsOkAndHolds(ElementsAre("ご", "じゅー", "さん", "と", "なな",
                                       "ぶん", "の", "いち")));
  EXPECT_THAT(VerbalizeFractionReadings("53", "8", "9"),
              IsOkAndHolds(ElementsAre("ご", "じゅー", "さん", "と", "きゅー",
                                       "ぶん", "の", "はち")));
  EXPECT_THAT(VerbalizeFractionReadings("5", "5", "2"),
              IsOkAndHolds(ElementsAre("ご", "と", "に", "ぶん", "の", "ご")));
  EXPECT_THAT(
      VerbalizeFractionReadings("5", "0", "4"),
      IsOkAndHolds(ElementsAre("ご", "と", "よん", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(
      VerbalizeFractionReadings("5", "7", "6"),
      IsOkAndHolds(ElementsAre("ご", "と", "ろく", "ぶん", "の", "なな")));
  EXPECT_THAT(
      VerbalizeFractionReadings("5", "2", "8"),
      IsOkAndHolds(ElementsAre("ご", "と", "はち", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("64", "9", "0"),
              IsOkAndHolds(ElementsAre("ろく", "じゅー", "よん", "と", "ぜろ",
                                       "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("64", "4", "2"),
              IsOkAndHolds(ElementsAre("ろく", "じゅー", "よん", "と", "に",
                                       "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("64", "6", "6"),
              IsOkAndHolds(ElementsAre("ろく", "じゅー", "よん", "と", "ろく",
                                       "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("64", "1", "8"),
              IsOkAndHolds(ElementsAre("ろく", "じゅー", "よん", "と", "はち",
                                       "ぶん", "の", "いち")));
  EXPECT_THAT(
      VerbalizeFractionReadings("6", "5", "3"),
      IsOkAndHolds(ElementsAre("ろく", "と", "さん", "ぶん", "の", "ご")));
  EXPECT_THAT(
      VerbalizeFractionReadings("6", "0", "5"),
      IsOkAndHolds(ElementsAre("ろく", "と", "ご", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(
      VerbalizeFractionReadings("6", "7", "7"),
      IsOkAndHolds(ElementsAre("ろく", "と", "なな", "ぶん", "の", "なな")));
  EXPECT_THAT(
      VerbalizeFractionReadings("6", "2", "9"),
      IsOkAndHolds(ElementsAre("ろく", "と", "きゅー", "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("75", "9", "1"),
              IsOkAndHolds(ElementsAre("なな", "じゅー", "ご", "と", "いち",
                                       "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("75", "4", "3"),
              IsOkAndHolds(ElementsAre("なな", "じゅー", "ご", "と", "さん",
                                       "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("75", "6", "7"),
              IsOkAndHolds(ElementsAre("なな", "じゅー", "ご", "と", "なな",
                                       "ぶん", "の", "ろく")));
  EXPECT_THAT(VerbalizeFractionReadings("75", "1", "9"),
              IsOkAndHolds(ElementsAre("なな", "じゅー", "ご", "と", "きゅー",
                                       "ぶん", "の", "いち")));
  EXPECT_THAT(
      VerbalizeFractionReadings("7", "3", "0"),
      IsOkAndHolds(ElementsAre("なな", "と", "ぜろ", "ぶん", "の", "さん")));
  EXPECT_THAT(
      VerbalizeFractionReadings("7", "5", "4"),
      IsOkAndHolds(ElementsAre("なな", "と", "よん", "ぶん", "の", "ご")));
  EXPECT_THAT(
      VerbalizeFractionReadings("7", "0", "6"),
      IsOkAndHolds(ElementsAre("なな", "と", "ろく", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(
      VerbalizeFractionReadings("7", "7", "8"),
      IsOkAndHolds(ElementsAre("なな", "と", "はち", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("86", "2", "0"),
              IsOkAndHolds(ElementsAre("はち", "じゅー", "ろく", "と", "ぜろ",
                                       "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("86", "9", "2"),
              IsOkAndHolds(ElementsAre("はち", "じゅー", "ろく", "と", "に",
                                       "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("86", "4", "4"),
              IsOkAndHolds(ElementsAre("はち", "じゅー", "ろく", "と", "よん",
                                       "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("86", "6", "8"),
              IsOkAndHolds(ElementsAre("はち", "じゅー", "ろく", "と", "はち",
                                       "ぶん", "の", "ろく")));
  EXPECT_THAT(
      VerbalizeFractionReadings("8", "3", "1"),
      IsOkAndHolds(ElementsAre("はち", "と", "いち", "ぶん", "の", "さん")));
  EXPECT_THAT(
      VerbalizeFractionReadings("8", "5", "5"),
      IsOkAndHolds(ElementsAre("はち", "と", "ご", "ぶん", "の", "ご")));
  EXPECT_THAT(
      VerbalizeFractionReadings("8", "0", "7"),
      IsOkAndHolds(ElementsAre("はち", "と", "なな", "ぶん", "の", "ぜろ")));
  EXPECT_THAT(
      VerbalizeFractionReadings("8", "7", "9"),
      IsOkAndHolds(ElementsAre("はち", "と", "きゅー", "ぶん", "の", "なな")));
  EXPECT_THAT(VerbalizeFractionReadings("97", "2", "1"),
              IsOkAndHolds(ElementsAre("きゅー", "じゅー", "なな", "と", "いち",
                                       "ぶん", "の", "に")));
  EXPECT_THAT(VerbalizeFractionReadings("97", "9", "3"),
              IsOkAndHolds(ElementsAre("きゅー", "じゅー", "なな", "と", "さん",
                                       "ぶん", "の", "きゅー")));
  EXPECT_THAT(VerbalizeFractionReadings("97", "4", "5"),
              IsOkAndHolds(ElementsAre("きゅー", "じゅー", "なな", "と", "ご",
                                       "ぶん", "の", "よん")));
  EXPECT_THAT(VerbalizeFractionReadings("97", "6", "9"),
              IsOkAndHolds(ElementsAre("きゅー", "じゅー", "なな", "と",
                                       "きゅー", "ぶん", "の", "ろく")));
  EXPECT_THAT(
      VerbalizeFractionReadings("9", "8", "0"),
      IsOkAndHolds(ElementsAre("きゅー", "と", "ぜろ", "ぶん", "の", "はち")));
  EXPECT_THAT(
      VerbalizeFractionReadings("9", "3", "2"),
      IsOkAndHolds(ElementsAre("きゅー", "と", "に", "ぶん", "の", "さん")));
  EXPECT_THAT(
      VerbalizeFractionReadings("9", "5", "6"),
      IsOkAndHolds(ElementsAre("きゅー", "と", "ろく", "ぶん", "の", "ご")));
  EXPECT_THAT(
      VerbalizeFractionReadings("9", "0", "8"),
      IsOkAndHolds(ElementsAre("きゅー", "と", "はち", "ぶん", "の", "ぜろ")));
}

}  // namespace
}  // namespace mecari
