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

#include "mecari/foreign_script/foreign_to_kana/romaji_to_kana.h"

#include <string>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/foreign_script/foreign_to_kana/hiragana_to_romaji.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari::foreign_to_kana {
namespace {

using ::absl_testing::IsOkAndHolds;

MATCHER(RoundTrips, "") {
  auto romaji_or = HiraganaToRomaji(arg);
  if (!romaji_or.ok()) {
    *result_listener << "failed to convert to Romaji: " << romaji_or.status();
    return false;
  }
  auto hiragana_or = RomajiToHiragana(*romaji_or);
  if (!hiragana_or.ok()) {
    *result_listener << "failed to convert back to Hiragana: "
                     << hiragana_or.status() << " (Romaji: " << *romaji_or
                     << ")";
    return false;
  }
  if (*hiragana_or != arg) {
    *result_listener << "expected " << arg << ", but got " << *hiragana_or
                     << " (Romaji: " << *romaji_or << ")";
    return false;
  }
  return true;
}

TEST(RomajiToKanaTest, NormalRomaji) {
  EXPECT_THAT(RomajiToHiragana("sakura"), IsOkAndHolds("さくら"));
}

TEST(RomajiToKanaTest, Macrons) {
  EXPECT_THAT(RomajiToHiragana("a-"), IsOkAndHolds("あー"));
  EXPECT_THAT(RomajiToHiragana("ka-"), IsOkAndHolds("かー"));
}

TEST(RomajiToKanaTest, Gemination) {
  EXPECT_THAT(RomajiToHiragana("kappa"), IsOkAndHolds("かっぱ"));
}

TEST(RomajiToKanaTest, EndOfWordGemination) {
  EXPECT_THAT(RomajiToHiragana("ka'"), IsOkAndHolds("かっ"));
}

TEST(RomajiToKanaTest, ThiConversion) {
  EXPECT_THAT(RomajiToHiragana("akuthibu"), IsOkAndHolds("あくてぃぶ"));
}

TEST(RomajiToKanaTest, TrailingNDot) {
  EXPECT_THAT(RomajiToHiragana("join."), IsOkAndHolds("じょいん"));
}

TEST(RomajiToKanaTest, SeparatorNDot) {
  EXPECT_THAT(RomajiToHiragana("join.araibu"),
              IsOkAndHolds("じょいんあらいぶ"));
}

TEST(RomajiToKanaTest, ZwiConversion) {
  EXPECT_THAT(RomajiToHiragana("zwi"), IsOkAndHolds("ずぃ"));
}

TEST(RomajiToKanaTest, RoundTrip) {
  EXPECT_THAT("おん", RoundTrips());
  EXPECT_THAT("あったか", RoundTrips());
  EXPECT_THAT("じょいんあらいぶ", RoundTrips());
  EXPECT_THAT("ろぅ", RoundTrips());
  EXPECT_THAT("あいてぃー", RoundTrips());
}

TEST(RomajiToKanaTest, Failure) {
  auto result = RomajiToHiragana("xyz");
  EXPECT_FALSE(result.ok());
}

TEST(CanConvertRomajiToHiraganaTest, ValidInputs) {
  EXPECT_TRUE(CanConvertRomajiToHiragana("sakura"));
  EXPECT_TRUE(CanConvertRomajiToHiragana("a-"));
  EXPECT_TRUE(CanConvertRomajiToHiragana("kappa"));
  EXPECT_TRUE(CanConvertRomajiToHiragana("ka'"));
  EXPECT_TRUE(CanConvertRomajiToHiragana("akuthibu"));
  EXPECT_TRUE(CanConvertRomajiToHiragana("join."));
  EXPECT_TRUE(CanConvertRomajiToHiragana("join.araibu"));
  EXPECT_TRUE(CanConvertRomajiToHiragana("zwi"));
}

TEST(CanConvertRomajiToHiraganaTest, InvalidInputs) {
  EXPECT_FALSE(CanConvertRomajiToHiragana("xyz"));
  EXPECT_FALSE(CanConvertRomajiToHiragana("q"));
}

TEST(CanConvertRomajiToHiraganaTest, AgreesWithRomajiToHiragana) {
  for (absl::string_view romaji : {"sakura", "a-", "kappa", "ka'", "join.",
                                   "join.araibu", "zwi", "xyz", "q"}) {
    EXPECT_EQ(CanConvertRomajiToHiragana(romaji), RomajiToHiragana(romaji).ok())
        << "Mismatch for: " << romaji;
  }
}

}  // namespace
}  // namespace mecari::foreign_to_kana
