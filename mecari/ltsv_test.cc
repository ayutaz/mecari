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

#include "mecari/ltsv.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

#define EXPECT_NOT_OK(expression) \
  EXPECT_THAT(expression, ::testing::Not(::absl_testing::IsOk()))

namespace mecari::io {
namespace {
using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::Pair;

TEST(LTSVTest, ParseTest) {
  LTSV ltsv;

  ABSL_EXPECT_OK(FromLTSVLine("abc:xyz\tcc:dd", ltsv));
  EXPECT_THAT(ltsv, ElementsAre(Pair("abc", "xyz"), Pair("cc", "dd")));

  ABSL_EXPECT_OK(FromLTSVLine("a:b\tc:d:e", ltsv));
  EXPECT_THAT(ltsv, ElementsAre(Pair("a", "b"), Pair("c", "d:e")));

  ABSL_EXPECT_OK(FromLTSVLine("a:\tc:d", ltsv));
  EXPECT_THAT(ltsv, ElementsAre(Pair("a", ""), Pair("c", "d")));

  EXPECT_NOT_OK(FromLTSVLine("abc", ltsv));
  EXPECT_THAT(ltsv, IsEmpty());

  EXPECT_NOT_OK(FromLTSVLine("abc\t", ltsv));
  EXPECT_THAT(ltsv, IsEmpty());

  EXPECT_NOT_OK(FromLTSVLine("\ttest", ltsv));
  EXPECT_NOT_OK(FromLTSVLine(":foo\t:bar", ltsv));
  EXPECT_NOT_OK(FromLTSVLine("abc:xy\tabc:zy", ltsv));  // duplicated key.
}

}  // namespace
}  // namespace mecari::io
