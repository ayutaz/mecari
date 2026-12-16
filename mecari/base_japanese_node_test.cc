// Copyright 2026 Google LLC.
// Modified 2026 by The Mecari Keihan fork contributors.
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

#include "mecari/base_japanese_node.h"

#include <cstdint>
#include <optional>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::testing::ElementsAre;

using Node = BaseJapaneseNode<BaseJapaneseSubNode>;

TEST(BaseJapaneseNodeTest, PronsSize) {
  Node node;
  node.add_pron("あ");
  node.add_pron("い");
  EXPECT_EQ(6, node.prons_size());
}

TEST(BaseJapaneseNodeTest, ConcatPron) {
  Node node;
  node.add_pron("あ");
  node.add_pron("い");
  EXPECT_EQ("あい", node.concat_pron());
}

TEST(BaseJapaneseNodeTest, FindProns) {
  const absl::string_view haystack = "あいたい";
  Node node;

  node.set_pron("あ");
  EXPECT_EQ(0, FindProns(haystack, node));

  node.set_pron("い");
  EXPECT_EQ(3, FindProns(haystack, node));

  node.set_pron("た");
  EXPECT_EQ(6, FindProns(haystack, node));

  node.set_pron("い");
  EXPECT_EQ(9, FindProns(haystack, node, 6));

  node.set_pron("たい");
  EXPECT_EQ(6, FindProns(haystack, node));

  node.set_pron("あ");
  node.add_pron("い");
  node.add_pron("たい");
  EXPECT_EQ(0, FindProns(haystack, node));

  node.set_pron("あ");
  node.add_pron("う");
  EXPECT_EQ(absl::string_view::npos, FindProns(haystack, node));

  node.set_pron("あい");
  node.add_pron("たい");
  node.add_pron("$");
  EXPECT_EQ(absl::string_view::npos, FindProns(haystack, node));
}

TEST(BaseJapaneseNodeTest, LexicalAccents) {
  Node node;
  node.set_pron("くりすます");
  BaseJapaneseSubNode& subnode = node.subnodes[0];
  EXPECT_TRUE(subnode.lex_accent_type().empty());
  EXPECT_EQ(subnode.lex_accent_type().size(), 0);
  subnode.set_lex_accent_type(absl::Span<const uint8_t>({0, 3}));
  EXPECT_FALSE(subnode.lex_accent_type().empty());
  EXPECT_EQ(subnode.lex_accent_type().size(), 2);
  EXPECT_THAT(subnode.lex_accent_type(), ElementsAre(0, 3));
}

// A compiled-lexicon pron part carries Tokyo-type types below
// `kKeihanLexicalAccentLexiconOffset` and Keihan-type accents from it on.
TEST(BaseJapaneseNodeTest, LexiconAccentsSplitTokyoAndKeihan) {
  Node node;
  node.set_pron("あめ");
  BaseJapaneseSubNode& subnode = node.subnodes[0];
  EXPECT_TRUE(subnode.keihan_lex_accents().empty());
  const uint8_t accents[] = {
      1, kKeihanLexicalAccentLexiconOffset +
             KeihanLexicalAccentCode({.low_onset = true, .type = 2})};
  subnode.set_lexicon_accents(absl::MakeConstSpan(accents));
  EXPECT_THAT(subnode.lex_accent_type(), ElementsAre(1));
  EXPECT_THAT(subnode.keihan_lex_accents(),
              ElementsAre(KeihanLexicalAccent{.low_onset = true, .type = 2}));

  // Tokyo-type lexicons are read as before.
  const uint8_t tokyo[] = {0, 3};
  subnode.set_lexicon_accents(absl::MakeConstSpan(tokyo));
  EXPECT_THAT(subnode.lex_accent_type(), ElementsAre(0, 3));
  EXPECT_TRUE(subnode.keihan_lex_accents().empty());

  // `copy_lex_accent_type_from` copies both.
  subnode.set_lexicon_accents(absl::MakeConstSpan(accents));
  BaseJapaneseSubNode copy;
  copy.copy_lex_accent_type_from(subnode);
  EXPECT_THAT(copy.lex_accent_type(), ElementsAre(1));
  EXPECT_EQ(copy.keihan_lex_accents(), subnode.keihan_lex_accents());
}

TEST(BaseJapaneseNodeTest, InlineOracleAccentLowOnset) {
  JapaneseSubNodeInlineOracleAccentData data;
  EXPECT_EQ(data.oracle_accent(), std::nullopt);
  data.set_oracle_accent(true, 2, /*low_onset=*/true);
  EXPECT_EQ(data.oracle_accent(),
            (JapaneseAccentLabel{
                .phrase_start = true, .type = 2, .low_onset = true}));
  data.set_oracle_accent(true, 2);
  EXPECT_EQ(data.oracle_accent(),
            (JapaneseAccentLabel{.phrase_start = true, .type = 2}));
}

}  // namespace
}  // namespace mecari
