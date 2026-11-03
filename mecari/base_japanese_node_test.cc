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

#include "mecari/base_japanese_node.h"

#include <cstdint>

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

}  // namespace
}  // namespace mecari
