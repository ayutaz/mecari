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

#include "mecari/foreign_script/foreign_to_kana/short_string_prefix_map.h"

#include <optional>

#include "absl/status/status_matchers.h"
#include "flatbuffers/buffer.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/foreign_script/foreign_to_kana/prefix_map_test_data_embed.h"
#include "mecari/foreign_script/foreign_to_kana/short_string_prefix_map.lite.fbs.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari::foreign_to_kana {
namespace {

class ShortStringPrefixMapTest : public ::testing::Test {
 protected:
  void SetUp() override {
    ABSL_ASSERT_OK_AND_ASSIGN(
        map_, ShortStringPrefixMap::Create(
                  flatbuffers::GetRoot<ShortStringPrefixMapDataFb>(
                      prefix_map_test_data_embed_create()[0].data)));
  }

  std::optional<ShortStringPrefixMap> map_;
};

TEST_F(ShortStringPrefixMapTest, LongestPrefixMatch) {
  EXPECT_EQ(map_->LongestPrefixMatch("abc").value, "1");
  EXPECT_EQ(map_->LongestPrefixMatch("abcd").value, "1");
  EXPECT_EQ(map_->LongestPrefixMatch("bc").value, "2");
  EXPECT_EQ(map_->LongestPrefixMatch("b").value, "");
  EXPECT_EQ(map_->LongestPrefixMatch("").value, "");
}

TEST_F(ShortStringPrefixMapTest, IsKeyPrefix) {
  // TSV content (keys):  "abc", "bc", "cde", "de", "e"

  // Exact keys are valid key prefixes.
  EXPECT_TRUE(map_->IsKeyPrefix("e"));
  EXPECT_TRUE(map_->IsKeyPrefix("bc"));
  EXPECT_TRUE(map_->IsKeyPrefix("de"));
  EXPECT_TRUE(map_->IsKeyPrefix("abc"));
  EXPECT_TRUE(map_->IsKeyPrefix("cde"));

  // Genuine proper prefixes: strings that are strict prefixes of some key.
  EXPECT_TRUE(map_->IsKeyPrefix("a"));
  EXPECT_TRUE(map_->IsKeyPrefix("ab"));
  EXPECT_TRUE(map_->IsKeyPrefix("b"));
  EXPECT_TRUE(map_->IsKeyPrefix("c"));
  EXPECT_TRUE(map_->IsKeyPrefix("cd"));
  EXPECT_TRUE(map_->IsKeyPrefix("d"));

  // Strings that share no prefix with any key.
  EXPECT_FALSE(map_->IsKeyPrefix("x"));
  EXPECT_FALSE(map_->IsKeyPrefix("xy"));
  // "b" is a prefix of "bc", but "ba" is not
  EXPECT_FALSE(map_->IsKeyPrefix("ba"));

  // Empty string is never a valid prefix.
  EXPECT_FALSE(map_->IsKeyPrefix(""));

  // A string longer than the longest key cannot be a valid prefix.
  EXPECT_FALSE(map_->IsKeyPrefix("abcd"));
  EXPECT_FALSE(map_->IsKeyPrefix("cdex"));
}

}  // namespace
}  // namespace mecari::foreign_to_kana
