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

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/testing/readings_matcher.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::mecari::testing::ReadingsAre;
using ::testing::Not;

TEST(JapaneseDateVerbalizationTest, VerbalizeDate) {
  EXPECT_THAT(
      VerbalizeDate(2013, 1, 13, PronType::kProns),
      IsOkAndHolds(ReadingsAre({"にせん", "じゅー", "さん", "ねん", "いち",
                                "がつ", "じゅー", "さん", "にち"})));
  EXPECT_THAT(
      VerbalizeDate(2013, 1, 13, PronType::kProns),
      IsOkAndHolds(ReadingsAre({"にせん", "じゅー", "さん", "ねん", "いち",
                                "がつ", "じゅー", "さん", "にち"})));
  EXPECT_THAT(VerbalizeDate(13, 1, 13, PronType::kProns),
              IsOkAndHolds(ReadingsAre({"じゅー", "さん", "ねん", "いち",
                                        "がつ", "じゅー", "さん", "にち"})));
  EXPECT_THAT(VerbalizeDate(1999, 12, 31, PronType::kProns),
              IsOkAndHolds(ReadingsAre(
                  {"せん", "きゅーひゃく", "きゅー", "じゅー", "きゅー", "ねん",
                   "じゅー", "に", "がつ", "さん", "じゅー", "いち", "にち"})));
  EXPECT_THAT(VerbalizeDate(2014, 1, 10, PronType::kProns),
              IsOkAndHolds(ReadingsAre({"にせん", "じゅー", "よ", "ねん",
                                        "いち", "がつ", "とー", "か"})));
  EXPECT_THAT(VerbalizeDate(1802, 1, 1, PronType::kProns),
              IsOkAndHolds(ReadingsAre({"せん", "はっぴゃく", "に", "ねん",
                                        "いち", "がつ", "ついたち"})));
  EXPECT_THAT(VerbalizeDate(14, 4, 4, PronType::kProns),
              IsOkAndHolds(ReadingsAre(
                  {"じゅー", "よ", "ねん", "し", "がつ", "よっ", "か"})));
  EXPECT_THAT(
      VerbalizeDate(4, 7, 7, PronType::kProns),
      IsOkAndHolds(ReadingsAre({"よ", "ねん", "しち", "がつ", "なの", "か"})));
}

TEST(JapaneseDateVerbalizationTest, VerbalizeDateReadings) {
  EXPECT_THAT(
      VerbalizeDate(2013, 1, 13, PronType::kReadings),
      IsOkAndHolds(ReadingsAre({"にせん", "じゅう", "さん", "ねん", "いち",
                                "がつ", "じゅう", "さん", "にち"})));
  EXPECT_THAT(VerbalizeDate(1999, 12, 31, PronType::kReadings),
              IsOkAndHolds(ReadingsAre(
                  {"せん", "きゅうひゃく", "きゅう", "じゅう", "きゅう", "ねん",
                   "じゅう", "に", "がつ", "さん", "じゅう", "いち", "にち"})));
}

TEST(JapaneseDateVerbalizationTest, VerbalizeDateInvalid) {
  EXPECT_THAT(VerbalizeDate(1900, 0, 1, PronType::kProns), Not(IsOk()));
  EXPECT_THAT(VerbalizeDate(1900, 13, 1, PronType::kProns), Not(IsOk()));
  EXPECT_THAT(VerbalizeDate(1900, 1, 0, PronType::kProns), Not(IsOk()));
  EXPECT_THAT(VerbalizeDate(1900, 1, 32, PronType::kProns), Not(IsOk()));
}

}  // namespace
}  // namespace mecari
