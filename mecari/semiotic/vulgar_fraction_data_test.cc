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

#include "mecari/semiotic/vulgar_fraction_data.h"

#include <optional>
#include <utility>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

TEST(VulgarFractionDataTest, GetVulgarFractionValue) {
  const auto get =
      [](absl::string_view input) -> std::optional<std::pair<int, int>> {
    const auto result = GetVulgarFractionValue(input);
    if (!result.has_value()) return std::nullopt;
    return std::make_optional(
        std::make_pair(result->numerator, result->denominator));
  };
  const auto frac = [](int num, int denom) {
    return std::make_optional(std::make_pair(num, denom));
  };

  EXPECT_EQ(get("¼"), frac(1, 4));
  EXPECT_EQ(get("½"), frac(1, 2));
  EXPECT_EQ(get("¾"), frac(3, 4));
  EXPECT_EQ(get("⅐"), frac(1, 7));
  EXPECT_EQ(get("⅑"), frac(1, 9));
  EXPECT_EQ(get("⅒"), frac(1, 10));
  EXPECT_EQ(get("⅓"), frac(1, 3));
  EXPECT_EQ(get("⅔"), frac(2, 3));
  EXPECT_EQ(get("⅕"), frac(1, 5));
  EXPECT_EQ(get("⅖"), frac(2, 5));
  EXPECT_EQ(get("⅗"), frac(3, 5));
  EXPECT_EQ(get("⅘"), frac(4, 5));
  EXPECT_EQ(get("⅙"), frac(1, 6));
  EXPECT_EQ(get("⅚"), frac(5, 6));
  EXPECT_EQ(get("⅛"), frac(1, 8));
  EXPECT_EQ(get("⅜"), frac(3, 8));
  EXPECT_EQ(get("⅝"), frac(5, 8));
  EXPECT_EQ(get("⅞"), frac(7, 8));
}

}  // namespace
}  // namespace mecari
