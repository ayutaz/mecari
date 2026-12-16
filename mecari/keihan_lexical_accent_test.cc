// Copyright 2026 The Mecari Keihan fork contributors.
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

#include "mecari/keihan_lexical_accent.h"

#include <cstdint>

#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"

namespace mecari {
namespace {

using ::absl_testing::IsOkAndHolds;
using ::absl_testing::StatusIs;
using ::testing::ElementsAre;

constexpr KeihanLexicalAccent H(uint8_t type) {
  return {.low_onset = false, .type = type};
}
constexpr KeihanLexicalAccent L(uint8_t type) {
  return {.low_onset = true, .type = type};
}

TEST(KeihanLexicalAccentTest, ParsesUenoNotation) {
  EXPECT_THAT(ParseKeihanLexicalAccent("H0"), IsOkAndHolds(H(0)));
  EXPECT_THAT(ParseKeihanLexicalAccent("H1"), IsOkAndHolds(H(1)));
  EXPECT_THAT(ParseKeihanLexicalAccent("H5"), IsOkAndHolds(H(5)));
  EXPECT_THAT(ParseKeihanLexicalAccent("L0"), IsOkAndHolds(L(0)));
  EXPECT_THAT(ParseKeihanLexicalAccent("L2"), IsOkAndHolds(L(2)));
  EXPECT_THAT(ParseKeihanLexicalAccent("L12"), IsOkAndHolds(L(12)));
  EXPECT_THAT(ParseKeihanLexicalAccent("H31"), IsOkAndHolds(H(31)));
}

TEST(KeihanLexicalAccentTest, L1IsError) {
  EXPECT_THAT(ParseKeihanLexicalAccent("L1"),
              StatusIs(absl::StatusCode::kInvalidArgument));
}

TEST(KeihanLexicalAccentTest, MalformedIsError) {
  for (const char* label :
       {"", "H", "L", "0", "2", "X2", "h2", "l2", "H-1", "L+2", "H2 ", " H2",
        "H2,", "HL2", "H32", "L99", "H0x"}) {
    EXPECT_THAT(ParseKeihanLexicalAccent(label),
                StatusIs(absl::StatusCode::kInvalidArgument))
        << "label: \"" << label << "\"";
  }
}

TEST(KeihanLexicalAccentTest, ToString) {
  EXPECT_EQ(KeihanLexicalAccentToString(H(0)), "H0");
  EXPECT_EQ(KeihanLexicalAccentToString(H(1)), "H1");
  EXPECT_EQ(KeihanLexicalAccentToString(L(0)), "L0");
  EXPECT_EQ(KeihanLexicalAccentToString(L(2)), "L2");
  EXPECT_EQ(KeihanLexicalAccentToString(L(12)), "L12");
}

TEST(KeihanLexicalAccentTest, CodeRoundTrip) {
  EXPECT_EQ(KeihanLexicalAccentCode(H(0)), 0);
  EXPECT_EQ(KeihanLexicalAccentCode(H(3)), 3);
  EXPECT_EQ(KeihanLexicalAccentCode(L(0)), 32);
  EXPECT_EQ(KeihanLexicalAccentCode(L(2)), 34);
  for (uint8_t code = 0; code < 64; ++code) {
    EXPECT_EQ(KeihanLexicalAccentCode(KeihanLexicalAccentFromCode(code)), code);
  }
}

TEST(KeihanLexicalAccentsTest, SetInCodeOrder) {
  KeihanLexicalAccents accents;
  EXPECT_TRUE(accents.empty());
  accents.Add(L(2));
  accents.Add(H(0));
  accents.Add(L(2));
  accents.Add(H(3));
  EXPECT_FALSE(accents.empty());
  EXPECT_EQ(accents.size(), 3);
  EXPECT_THAT(accents, ElementsAre(H(0), H(3), L(2)));

  const uint32_t codes[] = {34, 0, 3};
  EXPECT_EQ(KeihanLexicalAccents::FromCodes(absl::MakeConstSpan(codes)),
            accents);
}

}  // namespace
}  // namespace mecari
