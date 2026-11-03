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

#include "mecari/util.h"

#include <string>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

#define EXPECT_NOT_OK(expression) \
  EXPECT_THAT(expression, ::testing::Not(::absl_testing::IsOk()))

namespace mecari_util {
namespace {

TEST(UtilTest, IsMultipleScriptsTest) {
  EXPECT_TRUE(IsMultipleScripts("kΩ"));
  EXPECT_FALSE(IsMultipleScripts("CO2"));
  EXPECT_FALSE(IsMultipleScripts("m²"));
  EXPECT_TRUE(IsMultipleScripts("これはtest"));
  EXPECT_FALSE(IsMultipleScripts("No"));
  EXPECT_FALSE(IsMultipleScripts("hello"));
  EXPECT_FALSE(IsMultipleScripts("mr."));
  EXPECT_FALSE(IsMultipleScripts("don't"));
}

TEST(UtilTest, IsCaseSensitiveTest) {
  EXPECT_TRUE(IsCaseSensitive("これはtest"));
  EXPECT_TRUE(IsCaseSensitive("No"));
  EXPECT_FALSE(IsCaseSensitive("これは"));
  EXPECT_FALSE(IsCaseSensitive("123"));
}

TEST(UtilTest, IsAllCaps) {
  EXPECT_TRUE(IsAllCaps("ABC"));
  EXPECT_TRUE(IsAllCaps("РЖД"));
  EXPECT_FALSE(IsAllCaps("Abc"));
  EXPECT_FALSE(IsAllCaps("abc"));
  EXPECT_FALSE(IsAllCaps("123"));
}

TEST(UtilTest, StripTrailingWhitespace) {
  EXPECT_EQ(StripTrailingWhitespace("a  "), "a");
  EXPECT_EQ(StripTrailingWhitespace("a"), "a");
  EXPECT_EQ(StripTrailingWhitespace(" "), "");
  EXPECT_EQ(StripTrailingWhitespace("\r"), "");
}

TEST(UtilTest, StripLeadingWhitespace) {
  EXPECT_EQ(StripLeadingWhitespace("  a"), "a");
  EXPECT_EQ(StripLeadingWhitespace("a"), "a");
  EXPECT_EQ(StripLeadingWhitespace(" "), "");
  EXPECT_EQ(StripLeadingWhitespace("\r"), "");
}

TEST(UtilTest, IsWhitespace) {
  EXPECT_TRUE(IsWhitespace(' '));
  EXPECT_TRUE(IsWhitespace('\t'));
  EXPECT_TRUE(IsWhitespace('\n'));
  EXPECT_TRUE(IsWhitespace('\v'));
  EXPECT_TRUE(IsWhitespace('\f'));
  EXPECT_TRUE(IsWhitespace('\r'));
  EXPECT_TRUE(IsWhitespace(U'\u3000'));
  EXPECT_TRUE(IsWhitespace(U'\u00A0'));
  EXPECT_TRUE(IsWhitespace(U'\u0085'));
  EXPECT_TRUE(IsWhitespace(U'\u2028'));
  EXPECT_TRUE(IsWhitespace(U'\u2029'));

  EXPECT_FALSE(IsWhitespace('a'));
  EXPECT_FALSE(IsWhitespace('0'));
  EXPECT_FALSE(IsWhitespace('\a'));
  EXPECT_FALSE(IsWhitespace('\b'));
  EXPECT_FALSE(IsWhitespace(U'\u200B'));
}

}  // namespace
}  // namespace mecari_util
