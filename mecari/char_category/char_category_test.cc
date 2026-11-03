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

#include "mecari/char_category/char_category.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/char_category/char_category_enum.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

TEST(CharCategoryTest, BasicScripts) {
  // Latin
  EXPECT_EQ(GetCharacterCategoryAsEnum('A'), U_Latin_L);
  EXPECT_EQ(GetCharacterCategoryAsEnum('z'), U_Latin_L);
  EXPECT_EQ(GetCharacterCategoryAsChar('A'), 'A' + U_Latin_L);

  // Greek
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'α'), U_Greek_L);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'Ω'), U_Greek_L);

  // Cyrillic
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'я'), U_Cyrillic_L);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'Д'), U_Cyrillic_L);

  // Hiragana
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'あ'), U_Hiragana_L);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'ん'), U_Hiragana_L);

  // Katakana
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'ア'), U_Katakana_L);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'ン'), U_Katakana_L);

  // Han (Kanji)
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'漢'), U_Han_L);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'字'), U_Han_L);

  // Hangul
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'한'), U_Hangul_L);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'글'), U_Hangul_L);
}

TEST(CharCategoryTest, Numbers) {
  // Decimal digits -> U_General_Nd
  EXPECT_EQ(GetCharacterCategoryAsEnum('0'), U_General_Nd);
  EXPECT_EQ(GetCharacterCategoryAsEnum('9'), U_General_Nd);

  // Full-width digits -> U_General_Nd
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'０'), U_General_Nd);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'９'), U_General_Nd);

  // Roman numerals -> Latin_N
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'Ⅰ'), U_Latin_N);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'Ⅻ'), U_Latin_N);

  // Kanji numbers with category Nl/No (e.g. 〇 U+3007)
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'〇'), U_Han_N);
}

TEST(CharCategoryTest, Choonpu) {
  // KATAKANA-HIRAGANA PROLONGED SOUND MARK (U+30FC):
  // Unicode script is Common, General Category is Lm (Modifier Letter).
  // Must match previous behavior (U_General_Lm).
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'ー'), U_General_Lm);
  EXPECT_EQ(GetCharacterCategoryAsChar(U'ー'),
            CharacterCategoryAsChar(U_General_Lm));

  // Half-width prolonged sound mark (U+FF70):
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'ｰ'), U_General_Lm);
  EXPECT_EQ(GetCharacterCategoryAsChar(U'ｰ'),
            CharacterCategoryAsChar(U_General_Lm));
}

TEST(CharCategoryTest, KanaIterationMarks) {
  // Hiragana iteration marks (U+309D, U+309E)
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'ゝ'), U_Hiragana_L);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'ゞ'), U_Hiragana_L);

  // Katakana iteration marks (U+30FD, U+30FE)
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'ヽ'), U_Katakana_L);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'ヾ'), U_Katakana_L);

  // Kanji iteration mark (U+3005)
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'々'), U_Han_L);
}

TEST(CharCategoryTest, Whitespace) {
  // Standard ASCII whitespace
  EXPECT_EQ(GetCharacterCategoryAsEnum(' '), U_White_Space);
  EXPECT_EQ(GetCharacterCategoryAsEnum('\t'), U_White_Space);
  EXPECT_EQ(GetCharacterCategoryAsEnum('\n'), U_White_Space);
  EXPECT_EQ(GetCharacterCategoryAsEnum('\v'), U_White_Space);
  EXPECT_EQ(GetCharacterCategoryAsEnum('\f'), U_White_Space);
  EXPECT_EQ(GetCharacterCategoryAsEnum('\r'), U_White_Space);

  // Unicode space separators and full-width space
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'\u3000'), U_White_Space);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'\u00A0'), U_White_Space);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'\u2000'), U_White_Space);
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'\u2028'), U_White_Space);  // Line sep
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'\u2029'), U_White_Space);  // Para sep
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'\u0085'), U_White_Space);  // Next line

  // Control characters that are NOT whitespace must be U_General_Cc
  EXPECT_EQ(GetCharacterCategoryAsEnum('\a'), U_General_Cc);
  EXPECT_EQ(GetCharacterCategoryAsEnum('\b'), U_General_Cc);

  // Formatting characters that are NOT whitespace
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'\u200B'),
            U_General_Cf);  // Zero-width space
  EXPECT_EQ(GetCharacterCategoryAsEnum(U'\uFEFF'), U_General_Cf);  // BOM
}

TEST(CharCategoryTest, NonBmpCharacters) {
  // CJK Unified Ideographs Extension B (e.g. U+20000)
  EXPECT_EQ(GetCharacterCategoryAsEnum(0x20000), U_Han_L);

  // Emoji (e.g. U+1F600 GRINNING FACE -> So)
  EXPECT_EQ(GetCharacterCategoryAsEnum(0x1F600), U_General_So);
}

TEST(CharCategoryTest, HelperPredicates) {
  EXPECT_TRUE(CharCategoryIsLetter(CharacterCategoryAsChar(U_Latin_L)));
  EXPECT_TRUE(CharCategoryIsLetter(CharacterCategoryAsChar(U_Han_L)));
  EXPECT_TRUE(CharCategoryIsLetter(CharacterCategoryAsChar(U_Katakana_L)));
  EXPECT_FALSE(CharCategoryIsLetter(CharacterCategoryAsChar(U_White_Space)));
  EXPECT_FALSE(CharCategoryIsLetter(CharacterCategoryAsChar(U_General_Nd)));

  EXPECT_TRUE(CharCategoryIsPunct(CharacterCategoryAsChar(U_General_Po)));
  EXPECT_TRUE(CharCategoryIsPunct(CharacterCategoryAsChar(U_General_Ps)));
  EXPECT_FALSE(CharCategoryIsPunct(CharacterCategoryAsChar(U_Latin_L)));

  EXPECT_TRUE(CharCategoryIsSymbol(CharacterCategoryAsChar(U_General_Sm)));
  EXPECT_TRUE(CharCategoryIsSymbol(CharacterCategoryAsChar(U_General_Sc)));
  EXPECT_FALSE(CharCategoryIsSymbol(CharacterCategoryAsChar(U_Latin_L)));
}

}  // namespace
}  // namespace mecari
