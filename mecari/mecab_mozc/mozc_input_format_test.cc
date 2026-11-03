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

#include "mecari/mecab_mozc/mozc_input_format.h"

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

TEST(MozcInputFormatTest, ParseMozcInputFormat) {
  AnnotatedSentence sentence;

  {
    ABSL_EXPECT_OK(ParseMozcInputFormat("abc", &sentence));
    const AnnotatedSentence expected = ParseTextProtoOrDie(R"doc(
      tokens { surface: "abc" token_type: COMPOUND }
)doc");

    EXPECT_THAT(sentence, EqualsProto(expected));
  }

  {
    ABSL_EXPECT_OK(ParseMozcInputFormat("ab|cd", &sentence));
    const AnnotatedSentence expected = ParseTextProtoOrDie(R"doc(
      tokens { surface: "ab" token_type: COMPOUND }
      tokens { surface: "cd" token_type: COMPOUND }
)doc");

    EXPECT_THAT(sentence, EqualsProto(expected));
  }

  {
    ABSL_EXPECT_OK(ParseMozcInputFormat("ab|foo{c:C}bar", &sentence));
    const AnnotatedSentence expected = ParseTextProtoOrDie(R"doc(
      tokens { surface: "ab" token_type: COMPOUND }
      tokens { surface: "foo" token_type: COMPOUND }
      tokens { surface: "c" pron_parts { pron: "C" } token_type: COMPOUND }
      tokens { surface: "bar" token_type: COMPOUND }
)doc");

    EXPECT_THAT(sentence, EqualsProto(expected));
  }
  {
    ABSL_EXPECT_OK(ParseMozcInputFormat("a| b{foo:FOO} |de", &sentence));
    const AnnotatedSentence expected = ParseTextProtoOrDie(R"doc(
      tokens { surface: "a" token_type: COMPOUND }
      tokens { surface: "b" token_type: COMPOUND has_preceding_space: true }
      tokens { surface: "foo" pron_parts { pron: "FOO" } token_type: COMPOUND }
      tokens { surface: "de" token_type: COMPOUND has_preceding_space: true }
)doc");

    EXPECT_THAT(sentence, EqualsProto(expected));
  }
  {
    ABSL_EXPECT_OK(ParseMozcInputFormat("a| b{*foo:FOO} |de", &sentence));
    const AnnotatedSentence expected = ParseTextProtoOrDie(R"doc(
      tokens { surface: "a" token_type: COMPOUND }
      tokens { surface: "b" token_type: COMPOUND has_preceding_space: true }
      tokens { surface: "foo" pron_parts { pron: "FOO" } token_type: TOKEN }
      tokens { surface: "de" token_type: COMPOUND has_preceding_space: true }
)doc");

    EXPECT_THAT(sentence, EqualsProto(expected));
  }
  {
    ABSL_EXPECT_OK(ParseMozcInputFormat("a| b{@foo:FOO} |de", &sentence));
    const AnnotatedSentence expected = ParseTextProtoOrDie(R"doc(
      tokens { surface: "a" token_type:COMPOUND }
      tokens { surface: "b" token_type:COMPOUND has_preceding_space: true}
      tokens { surface: "foo" pron_parts { pron: "FOO" } token_type: LITERAL }
      tokens { surface: "de" token_type: COMPOUND has_preceding_space: true }
)doc");

    EXPECT_THAT(sentence, EqualsProto(expected));
  }
  {
    ABSL_EXPECT_OK(
        ParseMozcInputFormat(" a|{foo:FOO} {bar:BAR}abc|de ", &sentence));
    const AnnotatedSentence expected = ParseTextProtoOrDie(R"doc(
      tokens { surface: "a"   token_type: COMPOUND }
      tokens { surface: "foo" pron_parts { pron: "FOO" } token_type: COMPOUND }
      tokens { surface: "bar" pron_parts { pron: "BAR" } token_type: COMPOUND has_preceding_space: true }
      tokens { surface: "abc" token_type: COMPOUND }
      tokens { surface: "de" token_type: COMPOUND }
)doc");

    EXPECT_THAT(sentence, EqualsProto(expected));
  }
}

}  // namespace
}  // namespace mecari
