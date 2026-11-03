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

#include "mecari/testing/parse_text_proto.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

TEST(ParseTextProtoTest, ExplicitAndImplicitTypes) {
  const auto explicit_tok =
      ParseTextProtoOrDie<Token>(R"pb(surface: "テスト")pb");
  EXPECT_EQ(explicit_tok.surface(), "テスト");

  Token implicit_tok = ParseTextProtoOrDie(R"pb(surface: "かな")pb");
  EXPECT_EQ(implicit_tok.surface(), "かな");
}

}  // namespace
}  // namespace mecari
