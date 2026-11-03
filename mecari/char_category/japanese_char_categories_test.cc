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

#include "mecari/char_category/japanese_char_categories.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/char_category/char_category.h"
#include "mecari/char_category/char_category_enum.h"
#include "mecari/text.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

TEST(JapaneseCharacterCategoriesTest, Category_Basic) {
  ABSL_ASSERT_OK_AND_ASSIGN(const auto text, Text::FromUTF8("テストab"));
  const JapaneseCharacterCategories categories{text};
  EXPECT_EQ(categories[0], CharacterCategoryAsChar(U_Katakana_L));
  EXPECT_EQ(categories[1], CharacterCategoryAsChar(U_Katakana_L));
  EXPECT_EQ(categories[2], CharacterCategoryAsChar(U_Katakana_L));
  EXPECT_EQ(categories[3], CharacterCategoryAsChar(U_Latin_L));
  EXPECT_EQ(categories[4], CharacterCategoryAsChar(U_Latin_L));
  EXPECT_EQ(categories[5], CharacterCategoryAsChar(U_General_Other));
}

TEST(JapaneseCharacterCategoriesTest, SkipWhitespaces_Basic) {
  ABSL_ASSERT_OK_AND_ASSIGN(const auto text, Text::FromUTF8("a  b"));
  const JapaneseCharacterCategories categories{text};
  const int b_index = 3;
  EXPECT_EQ(categories.FindLastPrecedingSpace(b_index), 1);
  EXPECT_EQ(categories.FindLastPrecedingSpace(b_index - 1), 1);
  EXPECT_EQ(categories.FindLastPrecedingSpace(0), 0);
}

TEST(JapaneseCharacterCategoriesTest, SkipWhitespaces_Complex) {
  ABSL_ASSERT_OK_AND_ASSIGN(const auto text, Text::FromUTF8("AB  C\t D EF"));
  const JapaneseCharacterCategories categories{text};
  EXPECT_EQ(11, categories.num_code_points());
  EXPECT_EQ(categories.SkipWhitespaces(0), 0);    // A
  EXPECT_EQ(categories.SkipWhitespaces(1), 1);    // B
  EXPECT_EQ(categories.SkipWhitespaces(2), 4);    // ' '
  EXPECT_EQ(categories.SkipWhitespaces(3), 4);    // ' '
  EXPECT_EQ(categories.SkipWhitespaces(4), 4);    // C
  EXPECT_EQ(categories.SkipWhitespaces(5), 7);    // '\t'
  EXPECT_EQ(categories.SkipWhitespaces(6), 7);    // ' '
  EXPECT_EQ(categories.SkipWhitespaces(7), 7);    // D
  EXPECT_EQ(categories.SkipWhitespaces(8), 9);    // ' '
  EXPECT_EQ(categories.SkipWhitespaces(9), 9);    // E
  EXPECT_EQ(categories.SkipWhitespaces(10), 10);  // F

  EXPECT_EQ(categories.SkipWhitespacesBackward(0), 0);    // A
  EXPECT_EQ(categories.SkipWhitespacesBackward(1), 1);    // B
  EXPECT_EQ(categories.SkipWhitespacesBackward(2), 1);    // ' '
  EXPECT_EQ(categories.SkipWhitespacesBackward(3), 1);    // ' '
  EXPECT_EQ(categories.SkipWhitespacesBackward(4), 4);    // C
  EXPECT_EQ(categories.SkipWhitespacesBackward(5), 4);    // '\t'
  EXPECT_EQ(categories.SkipWhitespacesBackward(6), 4);    // ' '
  EXPECT_EQ(categories.SkipWhitespacesBackward(7), 7);    // D
  EXPECT_EQ(categories.SkipWhitespacesBackward(8), 7);    // ' '
  EXPECT_EQ(categories.SkipWhitespacesBackward(9), 9);    // E
  EXPECT_EQ(categories.SkipWhitespacesBackward(10), 10);  // F
}

TEST(JapaneseCharacterCategoriesTest, CarriageReturn) {
  ABSL_ASSERT_OK_AND_ASSIGN(const auto text, Text::FromUTF8("\r"));
  const JapaneseCharacterCategories categories{text};
  EXPECT_EQ(categories.num_code_points(), 1);
  EXPECT_TRUE(categories.is_whitespace(0));
}

}  // namespace
}  // namespace mecari
