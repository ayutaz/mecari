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

#include "mecari/substring_distances.h"

#include <cstddef>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <optional>
#include <ostream>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/strings/escaping.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "marisa/base.h"
#include "marisa/keyset.h"
#include "marisa/trie.h"
#include "mecari/text.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {

std::ostream& operator<<(std::ostream& out,
                         const SubstringDistances::Substring& substr) {
  return out << "\"" << absl::Utf8SafeCEscape(substr.str) << "\"";
}

namespace {

using ::testing::ElementsAreArray;
using ::testing::Eq;
using ::testing::Field;
using ::testing::Optional;

auto SubstringStrEq(absl::string_view key) {
  return Field("key", &SubstringDistances::Substring::str, Eq(key));
}

auto SubstringStrsEq(const std::initializer_list<absl::string_view> strs) {
  std::vector<decltype(SubstringStrEq(""))> element_matchers;
  element_matchers.reserve(strs.size());
  for (const auto str : strs) element_matchers.push_back(SubstringStrEq(str));
  return ElementsAreArray(element_matchers);
}

std::unique_ptr<marisa::Trie> BuildTrie(
    std::initializer_list<absl::string_view> strings) {
  auto trie = std::make_unique<marisa::Trie>();
  marisa::Keyset keyset;
  for (const auto& str : strings) keyset.push_back(str);
  trie->build(keyset, MARISA_MIN_NUM_TRIES);
  return trie;
}

std::size_t FindCodePointIndex(const Text& text, absl::string_view needle) {
  return text.utf8_to_code_point_index(text.str().find(needle));
}

TEST(SubstringDistancesTest, Basic) {
  auto trie = BuildTrie({"市", "丁目", "ファクス"});
  ABSL_ASSERT_OK_AND_ASSIGN(auto text,
                            Text::FromUTF8("a市丁目市4-5丁目ファクスb"));
  auto analysis = SubstringDistances::Find(trie.get(), text);
  auto substrings = analysis.substrings;

  ASSERT_THAT(substrings, SubstringStrsEq({"市", "丁目", "ファクス"}));

  EXPECT_EQ(substrings[0].preceding_distance(0), std::nullopt);
  EXPECT_EQ(substrings[0].signed_distance(0), 1);
  EXPECT_THAT(substrings[0].following_distance(0), Optional(Eq(1)));

  const std::size_t shi_index = FindCodePointIndex(text, "市");
  EXPECT_THAT(substrings[0].preceding_distance(shi_index), Optional(Eq(0)));
  EXPECT_EQ(substrings[0].signed_distance(shi_index), 0);
  EXPECT_THAT(substrings[0].following_distance(shi_index), Optional(Eq(0)));

  const std::size_t dash_index = FindCodePointIndex(text, "-");

  // 市
  EXPECT_THAT(substrings[0].preceding_distance(dash_index), Optional(Eq(2)));
  EXPECT_EQ(substrings[0].signed_distance(dash_index), -2);
  EXPECT_EQ(substrings[0].following_distance(dash_index), std::nullopt);

  // 丁目
  EXPECT_THAT(substrings[1].preceding_distance(dash_index), Optional(Eq(4)));
  EXPECT_EQ(substrings[1].signed_distance(dash_index), 2);
  EXPECT_THAT(substrings[1].following_distance(dash_index), Optional(Eq(2)));

  // ファクス
  EXPECT_EQ(substrings[2].preceding_distance(dash_index), std::nullopt);
  EXPECT_EQ(substrings[2].signed_distance(dash_index), 4);
  EXPECT_THAT(substrings[2].following_distance(dash_index), Optional(Eq(4)));
}

}  // namespace
}  // namespace mecari
