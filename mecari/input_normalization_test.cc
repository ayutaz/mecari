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

#include "mecari/input_normalization.h"

#include <string>

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/unicode/icu_edits.h"
#include "unicode/edits.h"

namespace mecari {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::subako_nlp::MapForward;

TEST(InputNormalizationTest, NormalizeTextEmptyAndAscii) {
  EXPECT_THAT(NormalizeText(""), IsOkAndHolds(""));
  EXPECT_THAT(NormalizeText("abc"), IsOkAndHolds("abc"));
  EXPECT_THAT(NormalizeText("ABC"), IsOkAndHolds("ABC"));
  EXPECT_THAT(NormalizeText("123"), IsOkAndHolds("123"));
  EXPECT_THAT(NormalizeText("Hello, World!"), IsOkAndHolds("Hello, World!"));
}

TEST(InputNormalizationTest, NormalizeTextWhitespace) {
  EXPECT_THAT(NormalizeText(" ab   c "), IsOkAndHolds("ab c"));
  EXPECT_THAT(NormalizeText("  a  b  "), IsOkAndHolds("a b"));
  EXPECT_THAT(NormalizeText("1 2 3"), IsOkAndHolds("1 2 3"));
  EXPECT_THAT(NormalizeText("π ι κ"), IsOkAndHolds("π ι κ"));
  EXPECT_THAT(NormalizeText("Google Play"), IsOkAndHolds("Google Play"));
  EXPECT_THAT(NormalizeText("グーグル プレイ"),
              IsOkAndHolds("グーグル プレイ"));
  EXPECT_THAT(NormalizeText("ぐーぐる ぷれい"),
              IsOkAndHolds("ぐーぐる ぷれい"));
  EXPECT_THAT(NormalizeText("ガッツ 石松"), IsOkAndHolds("ガッツ 石松"));
  EXPECT_THAT(NormalizeText("東京 ドーム"), IsOkAndHolds("東京 ドーム"));
  EXPECT_THAT(NormalizeText("般゜若"), IsOkAndHolds("般゜若"));

  // Fullwidth ideographic space U+3000 collapsed and converted to halfwidth
  EXPECT_THAT(NormalizeText("Ａ　Ｂ"), IsOkAndHolds("A B"));

  // Only whitespace input produces empty string because trailing whitespace is
  // stripped
  EXPECT_THAT(NormalizeText("   \t  \n  "), IsOkAndHolds(""));
}

TEST(InputNormalizationTest, NormalizeTextFullwidthAndHalfwidth) {
  EXPECT_THAT(NormalizeText("ＡＢＣ"), IsOkAndHolds("ABC"));
  EXPECT_THAT(NormalizeText("１２３"), IsOkAndHolds("123"));
  EXPECT_THAT(NormalizeText("ｷﾀｰ"), IsOkAndHolds("キター"));
  EXPECT_THAT(NormalizeText("！＠()＊"), IsOkAndHolds("!@()*"));
}

TEST(InputNormalizationTest, NormalizeTextEnclosedAndLigatures) {
  EXPECT_THAT(NormalizeText("🄰"), IsOkAndHolds("A"));
  EXPECT_THAT(NormalizeText("ﬁ"), IsOkAndHolds("fi"));
}

TEST(InputNormalizationTest, NormalizeTextFractionsAndWaveDash) {
  EXPECT_THAT(NormalizeText("１⅔"), IsOkAndHolds("1⅔"));
  EXPECT_THAT(NormalizeText("あ〜"), IsOkAndHolds("あ〜"));
}

TEST(InputNormalizationTest, NormalizeTextMathematicalAlphanumeric) {
  EXPECT_THAT(NormalizeText("𝔸𝔹ℂ𝔻𝔼𝔽𝔾ℍ𝕀𝕁𝕂𝕃𝕄ℕ𝕆ℙℚℝ𝕊𝕋𝕌𝕍𝕎𝕏𝕐ℤ"),
              IsOkAndHolds("ABCDEFGHIJKLMNOPQRSTUVWXYZ"));
}

TEST(InputNormalizationTest, NormalizeTextLetterlikeSymbols) {
  EXPECT_THAT(NormalizeText("ℯ"), IsOkAndHolds("e"));
  // Currency mark ℳ should NOT be normalized
  EXPECT_THAT(NormalizeText("ℳ"), IsOkAndHolds("ℳ"));
  EXPECT_THAT(NormalizeText("™"), IsOkAndHolds("™"));
}

TEST(InputNormalizationTest, NormalizeTextCjkCompatibility) {
  EXPECT_THAT(NormalizeText("㌧㌦"), IsOkAndHolds("トンドル"));
  EXPECT_THAT(NormalizeText("ゟ"), IsOkAndHolds("より"));
}

TEST(InputNormalizationTest, NormalizeTextCjkCompatibilityWithSuperscripts) {
  EXPECT_THAT(NormalizeText("㎡"), IsOkAndHolds("m²"));
  EXPECT_THAT(NormalizeText("㎠"), IsOkAndHolds("cm²"));
  EXPECT_THAT(NormalizeText("㎢"), IsOkAndHolds("km²"));
  EXPECT_THAT(NormalizeText("mm²"), IsOkAndHolds("mm²"));
  EXPECT_THAT(NormalizeText("㎥"), IsOkAndHolds("m³"));
  EXPECT_THAT(NormalizeText("km³"), IsOkAndHolds("km³"));
  EXPECT_THAT(NormalizeText("dm²"), IsOkAndHolds("dm²"));
  EXPECT_THAT(NormalizeText("dm³"), IsOkAndHolds("dm³"));
  EXPECT_THAT(NormalizeText("㎨"), IsOkAndHolds("m/s²"));
  EXPECT_THAT(NormalizeText("㎯"), IsOkAndHolds("rad/s²"));
}

TEST(InputNormalizationTest, NormalizeTextBrailleOption) {
  // Default: for_braille = false -> circled alphanumerics are normalized
  EXPECT_THAT(NormalizeText("① ② ⑳ Ⓐ ⓪"), IsOkAndHolds("1 2 20 A 0"));

  // for_braille = true -> circled alphanumerics are preserved
  NormalizeTextOptions braille_opts{.for_braille = true};
  EXPECT_THAT(NormalizeText(braille_opts, "① ② ⑳ Ⓐ ⓿"),
              IsOkAndHolds("① ② ⑳ Ⓐ ⓿"));

  // for_braille = true -> numbers with GC_N_MASK other than
  // superscripts/subscripts are normalized with NFKC
  EXPECT_THAT(NormalizeText(braille_opts, "１２３"), IsOkAndHolds("123"));

  // Superscripts and subscripts are preserved
  EXPECT_THAT(NormalizeText(braille_opts, "x² x³ x¹ x⁰"),
              IsOkAndHolds("x² x³ x¹ x⁰"));
}

TEST(InputNormalizationTest, NormalizeTextCodePointReplacements) {
  // BiDi marks removed
  EXPECT_THAT(NormalizeText("\u200Eabc\u200F"), IsOkAndHolds("abc"));
  EXPECT_THAT(NormalizeText("\u202Atest\u202C"), IsOkAndHolds("test"));
  EXPECT_THAT(NormalizeText("\u2066\u2067\u2068\u2069"), IsOkAndHolds(""));

  // Punctuation normalized
  EXPECT_THAT(NormalizeText("‘single’ and ‚quote‛ and ´accent´"),
              IsOkAndHolds("'single' and 'quote' and 'accent'"));
  EXPECT_THAT(NormalizeText("a‐b‑c‒d–e—f―g−h⸺i⸻j﹣k－l"),
              IsOkAndHolds("a-b-c-d-e-f-g-h-i-j-k-l"));

  // Fraction slash (U+2044) is preserved as-is
  EXPECT_THAT(NormalizeText("2⁄3"), IsOkAndHolds("2⁄3"));
  EXPECT_THAT(NormalizeText({.for_braille = true}, "⅔"), IsOkAndHolds("2⁄3"));

  // Soft hyphen removed
  EXPECT_THAT(NormalizeText("co\u00ADdes"), IsOkAndHolds("codes"));

  // Word joiner (U+2060) removed
  EXPECT_THAT(NormalizeText("word\u2060joiner"), IsOkAndHolds("wordjoiner"));

  // Zero-width joiner (U+200D) preserved for emoji
  EXPECT_THAT(NormalizeText("🧑🏽\u200D❤\u200D🧑🏻"),
              IsOkAndHolds("🧑🏽\u200D❤\u200D🧑🏻"));

  // CJK compatibility ideograph replaced
  EXPECT_THAT(NormalizeText("山﨑"), IsOkAndHolds("山崎"));
}

TEST(InputNormalizationTest, NormalizeTextEditsTracking) {
  icu::Edits edits;

  // Unchanged text
  ASSERT_THAT(NormalizeText("hello", &edits), IsOkAndHolds("hello"));
  EXPECT_FALSE(edits.hasChanges());

  // Changed text: ＡＢＣ (9 bytes in UTF-8) -> ABC (3 bytes in UTF-8)
  ASSERT_THAT(NormalizeText("ＡＢＣ", &edits), IsOkAndHolds("ABC"));
  EXPECT_TRUE(edits.hasChanges());
  auto it = edits.getFineIterator();
  EXPECT_THAT(MapForward(it, 0), IsOkAndHolds(0));
  EXPECT_THAT(MapForward(it, 3), IsOkAndHolds(1));
  EXPECT_THAT(MapForward(it, 6), IsOkAndHolds(2));
  EXPECT_THAT(MapForward(it, 9), IsOkAndHolds(3));
}

TEST(InputNormalizationTest, ApplyRewrites) {
  // Choonpu between numbers replaced with half width dash
  std::string s1 = "1ー2ー3";
  EXPECT_THAT(ApplyRewrites(s1), IsOk());
  EXPECT_EQ(s1, "1-2-3");

  std::string s2 = "123ー456";
  EXPECT_THAT(ApplyRewrites(s2), IsOk());
  EXPECT_EQ(s2, "123-456");

  // Choonpu after katakana should NOT be replaced
  std::string s3 = "アー";
  EXPECT_THAT(ApplyRewrites(s3), IsOk());
  EXPECT_EQ(s3, "アー");

  // Equals between Katakana replaced with middle dot
  std::string s4 = "ジャン=マルク・エロー";
  EXPECT_THAT(ApplyRewrites(s4), IsOk());
  EXPECT_EQ(s4, "ジャン・マルク・エロー");

  std::string s5 = "ジャー=マルク=エロー";
  EXPECT_THAT(ApplyRewrites(s5), IsOk());
  EXPECT_EQ(s5, "ジャー・マルク・エロー");

  // Mathematical equals sign untouched
  std::string s6 = "1+2=3";
  EXPECT_THAT(ApplyRewrites(s6), IsOk());
  EXPECT_EQ(s6, "1+2=3");
}

TEST(InputNormalizationTest, ApplyRewritesEditsTracking) {
  std::string text = "1ー2";
  icu::Edits edits;
  edits.addUnchanged(text.size());

  EXPECT_THAT(ApplyRewrites(text, &edits), IsOk());
  EXPECT_EQ(text, "1-2");
  EXPECT_TRUE(edits.hasChanges());
  auto it = edits.getFineIterator();
  // "1" (1 byte) + "ー" (3 bytes) + "2" (1 byte) = 5 bytes
  // "1-2" = 3 bytes
  EXPECT_THAT(MapForward(it, 0), IsOkAndHolds(0));
  EXPECT_THAT(MapForward(it, 1), IsOkAndHolds(1));
  EXPECT_THAT(MapForward(it, 4), IsOkAndHolds(2));
  EXPECT_THAT(MapForward(it, 5), IsOkAndHolds(3));
}

TEST(InputNormalizationTest, NormalizeAndRewrite) {
  EXPECT_THAT(NormalizeAndRewrite(" １ー２ー３  "), IsOkAndHolds("1-2-3"));
  EXPECT_THAT(NormalizeAndRewrite("ジャン＝マルク・エロー  "),
              IsOkAndHolds("ジャン・マルク・エロー"));
  EXPECT_THAT(NormalizeAndRewrite("ＡＢＣ  1ー2  "), IsOkAndHolds("ABC 1-2"));

  // With Braille options: whitespace is preserved
  NormalizeTextOptions braille_opts{.for_braille = true};
  EXPECT_THAT(NormalizeAndRewrite(braille_opts, "①  １ー２ "),
              IsOkAndHolds("①  1-2 "));

  // With edits tracking
  icu::Edits edits;
  EXPECT_THAT(NormalizeAndRewrite(" １ー２ ", &edits), IsOkAndHolds("1-2"));
  EXPECT_TRUE(edits.hasChanges());
}

}  // namespace
}  // namespace mecari
