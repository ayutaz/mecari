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

#include "mecari/foreign_script/foreign_to_kana/hiragana_to_romaji.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/foreign_script/foreign_to_kana/romaji_to_kana.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari::foreign_to_kana {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::testing::Not;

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

TEST(HiraganaToRomajiTest, FullConversion) {
  EXPECT_THAT(HiraganaToRomaji("あったか"), IsOkAndHolds("attaka"));
  EXPECT_THAT(HiraganaToRomaji("じょいんあらいぶ"),
              IsOkAndHolds("join.araibu"));
  EXPECT_THAT(HiraganaToRomaji("べぇ"), IsOkAndHolds("bexe"));
  EXPECT_THAT(HiraganaToRomaji("えっちてぃーびー"),
              IsOkAndHolds("ecchithi-bi-"));
  EXPECT_THAT(HiraganaToRomaji("えってぃてぃーびー"),
              IsOkAndHolds("etthithi-bi-"));
  EXPECT_THAT(HiraganaToRomaji("ふ"), IsOkAndHolds("fu"));
  EXPECT_THAT(HiraganaToRomaji("ふぁ"), IsOkAndHolds("fa"));
  EXPECT_THAT(HiraganaToRomaji("ゔぁ"), IsOkAndHolds("va"));
  EXPECT_THAT(HiraganaToRomaji("ちぇ"), IsOkAndHolds("che"));
  EXPECT_THAT(HiraganaToRomaji("びとぅん"), IsOkAndHolds("bitwun."));
  EXPECT_THAT(HiraganaToRomaji("でゅーらー"), IsOkAndHolds("dhu-ra-"));
  EXPECT_THAT(HiraganaToRomaji("すたっふぶろぐ"),
              IsOkAndHolds("sutaffuburogu"));
  EXPECT_THAT(HiraganaToRomaji("ふるしぇっと"), IsOkAndHolds("furushetto"));
  // っ before a combined mora (しぃ): doubles base consonant (し→shi→'s').
  EXPECT_THAT(HiraganaToRomaji("あれっしぃ"), IsOkAndHolds("aresshixi"));
  EXPECT_THAT(HiraganaToRomaji("むう"), IsOkAndHolds("muu"));
}

TEST(HiraganaToRomajiTest, Failure) {
  EXPECT_THAT(HiraganaToRomaji("xyz"), Not(IsOk()));
}

TEST(HiraganaToRomajiTest, RoundTrip) {
  EXPECT_THAT("さてゅろす", RoundTrips());
  EXPECT_THAT("さちゅろす", RoundTrips());
  EXPECT_THAT("むう", RoundTrips());
  EXPECT_THAT("ああ", RoundTrips());
  EXPECT_THAT("ごっほ", RoundTrips());
  EXPECT_THAT("あったか", RoundTrips());
  EXPECT_THAT("じょいんあらいぶ", RoundTrips());
  EXPECT_THAT("べぇ", RoundTrips());
  EXPECT_THAT("ふぁ", RoundTrips());
  EXPECT_THAT("ゔぁ", RoundTrips());
  EXPECT_THAT("ちぇ", RoundTrips());
  EXPECT_THAT("んあ", RoundTrips());
  EXPECT_THAT("さんや", RoundTrips());
  EXPECT_THAT("びとぅん", RoundTrips());
  EXPECT_THAT("でゅーらー", RoundTrips());
  EXPECT_THAT("すたっふぶろぐ", RoundTrips());
  EXPECT_THAT("ふるしぇっと", RoundTrips());
  EXPECT_THAT("あれっしぃ", RoundTrips());
  EXPECT_THAT("うぉ", RoundTrips());
}

// NOLINTNEXTLINE(google-readability-function-size): Large but trivial.
TEST(HiraganaToRomajiTest, UnambiguousKeysRoundTrip) {
  EXPECT_THAT("あ", RoundTrips());
  EXPECT_THAT("ぁ", RoundTrips());
  EXPECT_THAT("い", RoundTrips());
  EXPECT_THAT("ぃ", RoundTrips());
  EXPECT_THAT("いぇ", RoundTrips());
  EXPECT_THAT("う", RoundTrips());
  EXPECT_THAT("ゔ", RoundTrips());
  EXPECT_THAT("ぅ", RoundTrips());
  EXPECT_THAT("ゔぁ", RoundTrips());
  EXPECT_THAT("ゔぃ", RoundTrips());
  EXPECT_THAT("うぃ", RoundTrips());
  EXPECT_THAT("ゔぇ", RoundTrips());
  EXPECT_THAT("うぇ", RoundTrips());
  EXPECT_THAT("ゔぉ", RoundTrips());
  EXPECT_THAT("ゔゃ", RoundTrips());
  EXPECT_THAT("ゔゅ", RoundTrips());
  EXPECT_THAT("ゔょ", RoundTrips());
  EXPECT_THAT("え", RoundTrips());
  EXPECT_THAT("ぇ", RoundTrips());
  EXPECT_THAT("お", RoundTrips());
  EXPECT_THAT("ぉ", RoundTrips());
  EXPECT_THAT("が", RoundTrips());
  EXPECT_THAT("か", RoundTrips());
  EXPECT_THAT("ぎ", RoundTrips());
  EXPECT_THAT("き", RoundTrips());
  EXPECT_THAT("ぎゃ", RoundTrips());
  EXPECT_THAT("きゃ", RoundTrips());
  EXPECT_THAT("ぎゅ", RoundTrips());
  EXPECT_THAT("きゅ", RoundTrips());
  EXPECT_THAT("ぎょ", RoundTrips());
  EXPECT_THAT("きょ", RoundTrips());
  EXPECT_THAT("ぐ", RoundTrips());
  EXPECT_THAT("く", RoundTrips());
  EXPECT_THAT("ぐぁ", RoundTrips());
  EXPECT_THAT("くぁ", RoundTrips());
  EXPECT_THAT("ぐぃ", RoundTrips());
  EXPECT_THAT("くぃ", RoundTrips());
  EXPECT_THAT("ぐぇ", RoundTrips());
  EXPECT_THAT("くぇ", RoundTrips());
  EXPECT_THAT("ぐぉ", RoundTrips());
  EXPECT_THAT("くぉ", RoundTrips());
  EXPECT_THAT("げ", RoundTrips());
  EXPECT_THAT("け", RoundTrips());
  EXPECT_THAT("ご", RoundTrips());
  EXPECT_THAT("こ", RoundTrips());
  EXPECT_THAT("さ", RoundTrips());
  EXPECT_THAT("ざ", RoundTrips());
  EXPECT_THAT("じ", RoundTrips());
  EXPECT_THAT("し", RoundTrips());
  EXPECT_THAT("じぇ", RoundTrips());
  EXPECT_THAT("しぇ", RoundTrips());
  EXPECT_THAT("じゃ", RoundTrips());
  EXPECT_THAT("しゃ", RoundTrips());
  EXPECT_THAT("じゅ", RoundTrips());
  EXPECT_THAT("しゅ", RoundTrips());
  EXPECT_THAT("じょ", RoundTrips());
  EXPECT_THAT("しょ", RoundTrips());
  EXPECT_THAT("す", RoundTrips());
  EXPECT_THAT("ず", RoundTrips());
  EXPECT_THAT("ずぃ", RoundTrips());
  EXPECT_THAT("せ", RoundTrips());
  EXPECT_THAT("ぜ", RoundTrips());
  EXPECT_THAT("そ", RoundTrips());
  EXPECT_THAT("ぞ", RoundTrips());
  EXPECT_THAT("だ", RoundTrips());
  EXPECT_THAT("た", RoundTrips());
  EXPECT_THAT("ち", RoundTrips());
  EXPECT_THAT("ぢ", RoundTrips());
  EXPECT_THAT("ちぇ", RoundTrips());
  EXPECT_THAT("ちゃ", RoundTrips());
  EXPECT_THAT("ちゅ", RoundTrips());
  EXPECT_THAT("ちょ", RoundTrips());
  EXPECT_THAT("っ", RoundTrips());
  EXPECT_THAT("づ", RoundTrips());
  EXPECT_THAT("つ", RoundTrips());
  EXPECT_THAT("つぁ", RoundTrips());
  EXPECT_THAT("つぃ", RoundTrips());
  EXPECT_THAT("つぇ", RoundTrips());
  EXPECT_THAT("つぉ", RoundTrips());
  EXPECT_THAT("で", RoundTrips());
  EXPECT_THAT("て", RoundTrips());
  EXPECT_THAT("でぃ", RoundTrips());
  EXPECT_THAT("てぃ", RoundTrips());
  EXPECT_THAT("でゅ", RoundTrips());
  EXPECT_THAT("ど", RoundTrips());
  EXPECT_THAT("と", RoundTrips());
  EXPECT_THAT("どぅ", RoundTrips());
  EXPECT_THAT("とぅ", RoundTrips());
  EXPECT_THAT("な", RoundTrips());
  EXPECT_THAT("に", RoundTrips());
  EXPECT_THAT("にゃ", RoundTrips());
  EXPECT_THAT("にゅ", RoundTrips());
  EXPECT_THAT("にょ", RoundTrips());
  EXPECT_THAT("ぬ", RoundTrips());
  EXPECT_THAT("ね", RoundTrips());
  EXPECT_THAT("の", RoundTrips());
  EXPECT_THAT("ば", RoundTrips());
  EXPECT_THAT("は", RoundTrips());
  EXPECT_THAT("ぱ", RoundTrips());
  EXPECT_THAT("び", RoundTrips());
  EXPECT_THAT("ひ", RoundTrips());
  EXPECT_THAT("ぴ", RoundTrips());
  EXPECT_THAT("びゃ", RoundTrips());
  EXPECT_THAT("ひゃ", RoundTrips());
  EXPECT_THAT("ぴゃ", RoundTrips());
  EXPECT_THAT("びゅ", RoundTrips());
  EXPECT_THAT("ひゅ", RoundTrips());
  EXPECT_THAT("ぴゅ", RoundTrips());
  EXPECT_THAT("びょ", RoundTrips());
  EXPECT_THAT("ひょ", RoundTrips());
  EXPECT_THAT("ぴょ", RoundTrips());
  EXPECT_THAT("ぶ", RoundTrips());
  EXPECT_THAT("ふ", RoundTrips());
  EXPECT_THAT("ぷ", RoundTrips());
  EXPECT_THAT("ふぁ", RoundTrips());
  EXPECT_THAT("ふぃ", RoundTrips());
  EXPECT_THAT("ふぇ", RoundTrips());
  EXPECT_THAT("ふぉ", RoundTrips());
  EXPECT_THAT("ふゃ", RoundTrips());
  EXPECT_THAT("ふゅ", RoundTrips());
  EXPECT_THAT("ふょ", RoundTrips());
  EXPECT_THAT("べ", RoundTrips());
  EXPECT_THAT("へ", RoundTrips());
  EXPECT_THAT("ぺ", RoundTrips());
  EXPECT_THAT("ぼ", RoundTrips());
  EXPECT_THAT("ほ", RoundTrips());
  EXPECT_THAT("ぽ", RoundTrips());
  EXPECT_THAT("ま", RoundTrips());
  EXPECT_THAT("み", RoundTrips());
  EXPECT_THAT("みゃ", RoundTrips());
  EXPECT_THAT("みゅ", RoundTrips());
  EXPECT_THAT("みょ", RoundTrips());
  EXPECT_THAT("む", RoundTrips());
  EXPECT_THAT("め", RoundTrips());
  EXPECT_THAT("も", RoundTrips());
  EXPECT_THAT("や", RoundTrips());
  EXPECT_THAT("ゆ", RoundTrips());
  EXPECT_THAT("よ", RoundTrips());
  EXPECT_THAT("ら", RoundTrips());
  EXPECT_THAT("り", RoundTrips());
  EXPECT_THAT("りゃ", RoundTrips());
  EXPECT_THAT("りゅ", RoundTrips());
  EXPECT_THAT("りょ", RoundTrips());
  EXPECT_THAT("る", RoundTrips());
  EXPECT_THAT("れ", RoundTrips());
  EXPECT_THAT("ろ", RoundTrips());
  EXPECT_THAT("わ", RoundTrips());
  EXPECT_THAT("を", RoundTrips());
  EXPECT_THAT("ん", RoundTrips());
}

TEST(HiraganaToRomajiTest, AmbiguousKeysMapToCorrectRomaji) {
  EXPECT_THAT(HiraganaToRomaji("でゃ"), IsOkAndHolds("dya"));
  EXPECT_THAT(HiraganaToRomaji("てゃ"), IsOkAndHolds("tha"));
  EXPECT_THAT(HiraganaToRomaji("てゅ"), IsOkAndHolds("thu"));
  EXPECT_THAT(HiraganaToRomaji("でょ"), IsOkAndHolds("dyo"));
  EXPECT_THAT(HiraganaToRomaji("てょ"), IsOkAndHolds("tho"));
}

}  // namespace
}  // namespace mecari::foreign_to_kana
