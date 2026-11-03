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

#include "mecari/code_point_distances.h"

#include <cstddef>
#include <optional>

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/text.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::testing::Eq;
using ::testing::Optional;

TEST(CodePointDistancesTest, Basic) {
  ABSL_ASSERT_OK_AND_ASSIGN(const auto text, Text::FromUTF8("=A-BC="));
  auto distances = CodePointDistances::Find(text, [&text](std::size_t i) {
    return text.code_point(i) == U'A' || text.code_point(i) == U'B' ||
           text.code_point(i) == U'C';
  });
  EXPECT_EQ(distances.preceding_distance(0), std::nullopt);       // =
  EXPECT_THAT(distances.preceding_distance(1), Optional(Eq(0)));  // A
  EXPECT_THAT(distances.preceding_distance(2), Optional(Eq(1)));  // -
  EXPECT_THAT(distances.preceding_distance(3), Optional(Eq(0)));  // B
  EXPECT_THAT(distances.preceding_distance(4), Optional(Eq(0)));  // C
  EXPECT_THAT(distances.preceding_distance(5), Optional(Eq(1)));  // =
  EXPECT_THAT(distances.preceding_distance(6), Optional(Eq(2)));

  EXPECT_THAT(distances.following_distance(0), Optional(Eq(1)));  // =
  EXPECT_THAT(distances.following_distance(1), Optional(Eq(0)));  // A
  EXPECT_THAT(distances.following_distance(2), Optional(Eq(1)));  // -
  EXPECT_THAT(distances.following_distance(3), Optional(Eq(0)));  // B
  EXPECT_THAT(distances.following_distance(4), Optional(Eq(0)));  // C
  EXPECT_EQ(distances.following_distance(5), std::nullopt);       // =
  EXPECT_EQ(distances.following_distance(6), std::nullopt);
}

TEST(CodePointDistancesTest, NoMatch) {
  ABSL_ASSERT_OK_AND_ASSIGN(const auto text, Text::FromUTF8("A"));
  auto distances =
      CodePointDistances::Find(text, [](std::size_t) { return false; });
  EXPECT_EQ(distances.preceding_distance(0), std::nullopt);
  EXPECT_EQ(distances.preceding_distance(1), std::nullopt);
  EXPECT_EQ(distances.following_distance(0), std::nullopt);
  EXPECT_EQ(distances.following_distance(1), std::nullopt);
}

}  // namespace
}  // namespace mecari
