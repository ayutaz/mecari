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

#include "mecari/corpus/merge_consecutive_literal_tokens.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/testing/parse_text_proto.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::mecari::ParseTextProtoOrDie;
using ::protobuf_matchers::EqualsProto;

TEST(MergeConsecutiveLiteralTokensTest, Merges) {
  AnnotatedSentence sentence = ParseTextProtoOrDie(R"pb(
    tokens { surface: "1" token_type: LITERAL }
    tokens { surface: "2" token_type: LITERAL }
    tokens { surface: "a" }
    tokens { surface: "2" token_type: LITERAL }
    tokens { surface: "3" token_type: LITERAL has_preceding_space: true }
    tokens { surface: "b" }
    tokens { surface: "4" token_type: LITERAL }
  )pb");
  ABSL_ASSERT_OK(MergeConsecutiveLiteralTokens(&sentence));
  EXPECT_THAT(sentence, EqualsProto(R"pb(
                tokens {
                  surface: "12"
                  pron_parts { pron: "*" }
                  token_type: LITERAL
                }
                tokens { surface: "a" }
                tokens {
                  surface: "2 3"
                  pron_parts { pron: "*" }
                  token_type: LITERAL
                }
                tokens { surface: "b" }
                tokens { surface: "4" token_type: LITERAL }
              )pb"));
}

}  // namespace
}  // namespace mecari
