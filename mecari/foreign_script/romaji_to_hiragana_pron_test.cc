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

#include "mecari/foreign_script/romaji_to_hiragana_pron.h"

#include <optional>

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

MATCHER_P(EqHiragana, pron, "") {
  const auto result = RomajiToHiraganaPron(arg);
  if (!result.has_value()) {
    *result_listener << "[" << arg << "] is not recognized as romaji";
    return false;
  } else if (*result != pron) {
    *result_listener << "\n            " << testing::PrintToString(*result);
    return false;
  }
  return true;
}

MATCHER_P2(EqHiraganaOpt, pron, options, "") {
  const auto result = RomajiToHiraganaPron(arg, options);
  if (!result.has_value()) {
    *result_listener << "[" << arg << "] is not recognized as romaji";
    return false;
  } else if (*result != pron) {
    *result_listener << "\n            " << testing::PrintToString(*result);
    return false;
  }
  return true;
}

TEST(RomajiToHiraganaTest, Basic) {
  EXPECT_THAT("Nihon", EqHiragana("にほん"));
  EXPECT_THAT("daigaku", EqHiragana("だいがく"));
  EXPECT_THAT("Shōdo", EqHiragana("しょーど"));
  EXPECT_THAT("Ōnishi", EqHiragana("おーにし"));
  EXPECT_THAT("Ohnishi", EqHiragana("おーにし"));
  EXPECT_THAT("oho", EqHiragana("おほ"));
  EXPECT_THAT("Nippon", EqHiragana("にっぽん"));
  EXPECT_THAT("māmēmīmōmū", EqHiragana("まーめーみーもーむー"));
  EXPECT_THAT("Labo", EqHiragana("らぼ"));
  EXPECT_THAT("Loto", EqHiragana("ろと"));
  EXPECT_THAT("Logo", EqHiragana("ろご"));
  EXPECT_THAT("Lingo", EqHiragana("りんご"));
  EXPECT_THAT("Shoko", EqHiragana("しょこ"));
  EXPECT_THAT("Shoco", EqHiragana("しょこ"));
  EXPECT_THAT("PERU", EqHiragana("ぺる"));
  EXPECT_THAT("emoji", EqHiragana("えもじ"));
  EXPECT_THAT("yayuyo", EqHiragana("やゆよ"));
  EXPECT_THAT("kyakyukyo", EqHiragana("きゃきゅきょ"));
  EXPECT_THAT("takei", EqHiragana("たけい"));
  EXPECT_THAT("Joō", EqHiragana("じょおー"));
  EXPECT_THAT("kannagi", EqHiragana("かんなぎ"));
}

TEST(RomajiToHiraganaTest, Hepburn) {
  EXPECT_THAT("rōmaji", EqHiragana("ろーまじ"));
  EXPECT_THAT("Fujisan", EqHiragana("ふじさん"));
  EXPECT_THAT("ocha", EqHiragana("おちゃ"));
  EXPECT_THAT("chiji", EqHiragana("ちじ"));
  EXPECT_THAT("chijimu", EqHiragana("ちじむ"));
  EXPECT_THAT("tsuzuku", EqHiragana("つずく"));
  EXPECT_THAT("watashi", EqHiragana("わたし"));
}

TEST(RomajiToHiraganaTest, Macrons) {
  EXPECT_THAT("ĀĪŪĒŌ", EqHiragana("あーいーうーえーおー"));
  EXPECT_THAT("āīūēō", EqHiragana("あーいーうーえーおー"));
}

TEST(RomajiToHiraganaTest, Circumflex) {
  EXPECT_THAT("ÂÎÛÊÔ", EqHiragana("あーいーうーえーおー"));
  EXPECT_THAT("âîûêô", EqHiragana("あーいーうーえーおー"));
}

TEST(RomajiToHiraganaTest, DoubleVowelElongation) {
  const auto default_opt = RomajiToHiraganaPronOptions{
      .double_vowel_elongation = DoubleVowelElongation::kFinalAndInitialOnly};
  const auto all_opt = RomajiToHiraganaPronOptions{
      .double_vowel_elongation = DoubleVowelElongation::kAll};
  const auto none_opt = RomajiToHiraganaPronOptions{
      .double_vowel_elongation = DoubleVowelElongation::kNone};

  // With kFinalAndInitialOnly (default):
  // - Initial is elongated ("oomori" -> "おーもり")
  // - Final is elongated ("kawaii" -> "かわいー", "baree" -> "ばれー")
  // - Internal is NOT elongated ("jaaku" -> "じゃあく", "mizuumi" ->
  // "みずうみ")
  // - "aan" is elongated ("あーん") because 'aa' is initial!
  EXPECT_THAT("oomori", EqHiraganaOpt("おーもり", default_opt));
  EXPECT_THAT("kawaii", EqHiraganaOpt("かわいー", default_opt));
  EXPECT_THAT("baree", EqHiraganaOpt("ばれー", default_opt));
  EXPECT_THAT("jaaku", EqHiraganaOpt("じゃあく", default_opt));
  EXPECT_THAT("mizuumi", EqHiraganaOpt("みずうみ", default_opt));
  EXPECT_THAT("aan", EqHiraganaOpt("あーん", default_opt));

  // With kAll:
  // - Everything is elongated
  EXPECT_THAT("oomori", EqHiraganaOpt("おーもり", all_opt));
  EXPECT_THAT("kawaii", EqHiraganaOpt("かわいー", all_opt));
  EXPECT_THAT("baree", EqHiraganaOpt("ばれー", all_opt));
  EXPECT_THAT("jaaku", EqHiraganaOpt("じゃーく", all_opt));
  EXPECT_THAT("mizuumi", EqHiraganaOpt("みずーみ", all_opt));
  EXPECT_THAT("aan", EqHiraganaOpt("あーん", all_opt));

  // With kNone:
  // - Nothing is elongated
  EXPECT_THAT("oomori", EqHiraganaOpt("おおもり", none_opt));
  EXPECT_THAT("kawaii", EqHiraganaOpt("かわいい", none_opt));
  EXPECT_THAT("baree", EqHiraganaOpt("ばれえ", none_opt));
  EXPECT_THAT("jaaku", EqHiraganaOpt("じゃあく", none_opt));
  EXPECT_THAT("mizuumi", EqHiraganaOpt("みずうみ", none_opt));
  EXPECT_THAT("aan", EqHiraganaOpt("ああん", none_opt));

  // Not affected by the setting (e + i or ū + u/etc.)
  EXPECT_THAT("gakusei", EqHiraganaOpt("がくせい", default_opt));
  EXPECT_THAT("gakusei", EqHiraganaOpt("がくせい", all_opt));
  EXPECT_THAT("yūutsu", EqHiraganaOpt("ゆーうつ", default_opt));
  EXPECT_THAT("yūutsu", EqHiraganaOpt("ゆーうつ", all_opt));
}

TEST(RomajiToHiraganaTest, ElongationOptions) {
  const auto oh_no =
      RomajiToHiraganaPronOptions{.support_oh_elongation = false};
  const auto oh_yes =
      RomajiToHiraganaPronOptions{.support_oh_elongation = true};

  EXPECT_EQ(RomajiToHiraganaPron("Ohnishi", oh_no), std::nullopt);
  EXPECT_THAT("Ohnishi", EqHiraganaOpt("おーにし", oh_yes));

  // "h" at the end of the word represents the long vowel "o".
  EXPECT_EQ(RomajiToHiraganaPron("tokyoh", oh_no), std::nullopt);
  EXPECT_THAT("tokyoh", EqHiraganaOpt("ときょー", oh_yes));
}

TEST(RomajiToHiraganaTest, KunreiShiki) {
  EXPECT_THAT("rômazi", EqHiragana("ろーまじ"));
  EXPECT_THAT("Huzisan", EqHiragana("ふじさん"));
  EXPECT_THAT("otya", EqHiragana("おちゃ"));
  EXPECT_THAT("zya", EqHiragana("じゃ"));
  EXPECT_THAT("tizi", EqHiragana("ちじ"));
  EXPECT_THAT("tizimu", EqHiragana("ちじむ"));
  EXPECT_THAT("tuzuku", EqHiragana("つずく"));
  EXPECT_THAT("girisya", EqHiragana("ぎりしゃ"));
}

TEST(RomajiToHiraganaTest, NihonShiki) {
  EXPECT_THAT("rômazi", EqHiragana("ろーまじ"));
  EXPECT_THAT("Huzisan", EqHiragana("ふじさん"));
  EXPECT_THAT("otya", EqHiragana("おちゃ"));
  EXPECT_THAT("dya", EqHiragana("ぢゃ"));
  EXPECT_THAT("tizi", EqHiragana("ちじ"));
  EXPECT_THAT("tidimu", EqHiragana("ちぢむ"));
  EXPECT_THAT("tuduku", EqHiragana("つづく"));
}

TEST(RomajiToHiraganaTest, WapuroRomaji) {
  // NB: Wāpuro rōmaji is only partially supported.
  //
  // Supporting it fully would result in unlikely pronunciation in the context
  // of TTS inputs (e.g. `xyi` → ぃ, `ltu` → `っ`)
  EXPECT_THAT("je", EqHiragana("じぇ"));
  EXPECT_THAT("jya", EqHiragana("じゃ"));
  EXPECT_THAT("la", EqHiragana("ら"));
  EXPECT_THAT("vu", EqHiragana("ゔ"));
  EXPECT_THAT("va", EqHiragana("ゔぁ"));
  EXPECT_THAT("vyu", EqHiragana("ゔゅ"));

  EXPECT_THAT("tsa", EqHiragana("つぁ"));
  EXPECT_THAT("ye", EqHiragana("いぇ"));

  EXPECT_THAT("thi", EqHiragana("てぃ"));
  EXPECT_THAT("dhi", EqHiragana("でぃ"));
  EXPECT_THAT("nyu", EqHiragana("にゅ"));
  EXPECT_THAT("nyo", EqHiragana("にょ"));
  EXPECT_THAT("fyu", EqHiragana("ふゅ"));
  EXPECT_THAT("perri",
              EqHiraganaOpt("ぺっり", RomajiToHiraganaPronOptions{
                                          .allow_r_gemination = true}));
  EXPECT_THAT("ruxu",
              EqHiraganaOpt("るぅ", RomajiToHiraganaPronOptions{
                                        .support_x_small_vowels = true}));
  EXPECT_THAT("xya", EqHiraganaOpt("ゃ", RomajiToHiraganaPronOptions{
                                             .support_x_small_vowels = true}));

  EXPECT_THAT("wi", EqHiragana("うぃ"));
  EXPECT_THAT("wu", EqHiragana("う"));
  EXPECT_THAT("we", EqHiragana("うぇ"));
  EXPECT_THAT("wo", EqHiragana("を"));

  // In Nihon-Shiki, `kwa/gwa` → くゎ/ぐゎ.
  // These are obsolete in modern Japanese, so we use Wāpuro rōmaji instead.
  EXPECT_THAT("kwa", EqHiragana("くぁ"));
  EXPECT_THAT("gwa", EqHiragana("ぐぁ"));
}

TEST(RomajiToHiraganaTest, NotRomaji) {
  EXPECT_EQ(RomajiToHiraganaPron("josh"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("yide"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("y"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("yy"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("v"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("vv"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("w"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("ww"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("tt"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("td"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("x"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("Ñ"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("Ħ"), std::nullopt);
  EXPECT_EQ(RomajiToHiraganaPron("ſ"), std::nullopt);

  // "r" is not geminatable by default.
  EXPECT_EQ(RomajiToHiraganaPron("airrace"), std::nullopt);

  // "x" small vowels are not supported by default.
  EXPECT_EQ(RomajiToHiraganaPron("ruxu"), std::nullopt);

  // Triple vowel is not Romaji.
  EXPECT_EQ(RomajiToHiraganaPron("aaa"), std::nullopt);
}

}  // namespace
}  // namespace mecari
