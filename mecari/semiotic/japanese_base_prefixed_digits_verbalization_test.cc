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

#include "mecari/semiotic/japanese_base_prefixed_digits_verbalization.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_number_verbalization.h"
#include "mecari/semiotic/testing/readings_matcher.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::mecari::testing::ReadingsAre;
using ::testing::Not;

TEST(VerbalizeBasePrefixedBinaryDigitsTest, BasicProns) {
  EXPECT_THAT(VerbalizeBasePrefixedBinaryDigits(Digits{0, 1, 1, 0},
                                                PronType::kReadings),
              IsOkAndHolds(ReadingsAre(
                  {"に", "しんすう", "ぜろ", "いち", "いち", "ぜろ"})));
}

TEST(VerbalizeBasePrefixedBinaryDigitsTest, BasicReadings) {
  EXPECT_THAT(
      VerbalizeBasePrefixedBinaryDigits(Digits{0, 1, 1, 0}, PronType::kProns),
      IsOkAndHolds(
          ReadingsAre({"に", "しんすー", "ぜろ", "いち", "いち", "ぜろ"})));
}

TEST(VerbalizeBasePrefixedBinaryDigitsTest, InvalidEmpty) {
  EXPECT_THAT(VerbalizeBasePrefixedBinaryDigits({}, PronType::kReadings),
              Not(IsOk()));
}

TEST(VerbalizeBasePrefixedBinaryDigitsTest, InvalidOutOfRange) {
  EXPECT_THAT(VerbalizeBasePrefixedBinaryDigits({2}, PronType::kReadings),
              Not(IsOk()));
}

TEST(VerbalizeBasePrefixedOctalDigitsTest, BasicProns) {
  EXPECT_THAT(
      VerbalizeBasePrefixedOctalDigits(Digits{1, 2, 3, 7}, PronType::kReadings),
      IsOkAndHolds(
          ReadingsAre({"はっ", "しんすう", "いち", "にー", "さん", "なな"})));
}

TEST(VerbalizeBasePrefixedOctalDigitsTest, BasicReadings) {
  EXPECT_THAT(
      VerbalizeBasePrefixedOctalDigits(Digits{1, 2, 3, 7}, PronType::kProns),
      IsOkAndHolds(
          ReadingsAre({"はっ", "しんすー", "いち", "にー", "さん", "なな"})));
}

TEST(VerbalizeBasePrefixedOctalDigitsTest, InvalidEmpty) {
  EXPECT_THAT(VerbalizeBasePrefixedOctalDigits({}, PronType::kReadings),
              Not(IsOk()));
}

TEST(VerbalizeBasePrefixedOctalDigitsTest, InvalidOutOfRange) {
  EXPECT_THAT(VerbalizeBasePrefixedOctalDigits({8}, PronType::kReadings),
              Not(IsOk()));
}

TEST(VerbalizeBasePrefixedHexadecimalDigitsTest, BasicProns) {
  EXPECT_THAT(
      VerbalizeBasePrefixedHexadecimalDigits("0A1F", PronType::kReadings),
      IsOkAndHolds(ReadingsAre(
          {"じゅうろく", "しんすう", "ぜろ", "えー", "いち", "えふ"})));
}

TEST(VerbalizeBasePrefixedHexadecimalDigitsTest, BasicReadings) {
  EXPECT_THAT(VerbalizeBasePrefixedHexadecimalDigits("0a1f", PronType::kProns),
              IsOkAndHolds(ReadingsAre(
                  {"じゅーろく", "しんすー", "ぜろ", "えー", "いち", "えふ"})));
}

TEST(VerbalizeBasePrefixedHexadecimalDigitsTest, InvalidEmpty) {
  EXPECT_THAT(VerbalizeBasePrefixedHexadecimalDigits("", PronType::kReadings),
              Not(IsOk()));
}

TEST(VerbalizeBasePrefixedHexadecimalDigitsTest, InvalidOutOfRange) {
  EXPECT_THAT(VerbalizeBasePrefixedHexadecimalDigits("G", PronType::kReadings),
              Not(IsOk()));
}

}  // namespace
}  // namespace mecari
