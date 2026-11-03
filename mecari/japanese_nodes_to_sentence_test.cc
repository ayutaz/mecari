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

#include "mecari/japanese_nodes_to_sentence.h"

#include <vector>

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/japanese_node_mecari_pron_only.h"
#include "mecari/japanese_node_populator_only.h"
#include "mecari/mecab_mozc/japanese_node_mecab.h"
#include "mecari/testing/parse_text_proto.h"
#include "mecari/text.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::mecari::ParseTextProtoOrDie;
using ::protobuf_matchers::EqualsProto;

template <typename NodeT>
class PopulateAnalyzerResultTest : public ::testing::Test {};

TYPED_TEST_SUITE_P(PopulateAnalyzerResultTest);

TYPED_TEST_P(PopulateAnalyzerResultTest, Basic) {
  using Node = TypeParam;

  ABSL_ASSERT_OK_AND_ASSIGN(const auto text,
                            Text::FromUTF8("京都大学 大学院."));

  Node node1(text.utf8_slice(0, 2), 0, 2);  // 京都
  node1.set_pron("きょーと", {2});

  Node node2(text.utf8_slice(2, 4), 2, 4);  // 大学
  node2.add_pron("だい", {3, 0});
  node2.add_pron("がく");

  Node node3(text.utf8_slice(5, 8), 4, 8);  // 大学院
  node3.set_pron("だいがくいん", {2});
  node3.add_attribute(Node::COMPOUND_NODE);

  Node node4(text.utf8_slice(8, 9), 8, 9);  // .
  node4.set_pron("sil-m");
  node4.add_attribute(Node::LITERAL_NODE);

  const std::vector<Node*> nodes = {&node1, &node2, &node3, &node4};

  AnnotatedSentence sentence;
  ABSL_EXPECT_OK(PopulateAnalyzerResult(text, nodes, &sentence));

  const AnnotatedSentence expected = ParseTextProtoOrDie(R"textproto(
      tokens {
        surface: "京都" pron_parts { pron: "きょーと" lex_accent_type: 2 }
      }
      tokens {
        surface: "大学"
        pron_parts { pron: "だい" lex_accent_type: [0, 3] }
        pron_parts { pron: "がく" }
      }
      tokens {
        surface: "大学院"
        pron_parts { pron: "だいがくいん" lex_accent_type:2 }
        token_type: COMPOUND
        has_preceding_space: true
      }
      tokens {
        surface: "."
        pron_parts { pron: "*" }
        token_type: LITERAL
      }
)textproto");

  EXPECT_THAT(sentence, EqualsProto(expected));
}

TYPED_TEST_P(PopulateAnalyzerResultTest, Sil) {
  using Node = TypeParam;

  ABSL_ASSERT_OK_AND_ASSIGN(const auto text, Text::FromUTF8(".("));

  Node node1(text.utf8_slice(0, 1), 0, 1);
  node1.set_pron("sil-m");
  node1.add_attribute(Node::ANY_SIL_NODE);

  Node node2(text.utf8_slice(1, 2), 1, 2);
  node2.set_pron("sil-s");
  node2.add_attribute(Node::ANY_SIL_NODE);

  const std::vector<Node*> nodes = {&node1, &node2};

  AnnotatedSentence sentence;
  ABSL_EXPECT_OK(PopulateAnalyzerResult(text, nodes, &sentence));

  const AnnotatedSentence expected = ParseTextProtoOrDie(R"textproto(
      tokens {
        surface: ".("
        pron_parts { pron: "sil" }
        token_type: COMPOUND
      }
)textproto");

  EXPECT_THAT(sentence, EqualsProto(expected));
}

REGISTER_TYPED_TEST_SUITE_P(PopulateAnalyzerResultTest, Basic, Sil);

INSTANTIATE_TYPED_TEST_SUITE_P(PopulatorOnlyNode, PopulateAnalyzerResultTest,
                               JapaneseNodePopulatorOnly);

INSTANTIATE_TYPED_TEST_SUITE_P(MecabNode, PopulateAnalyzerResultTest,
                               JapaneseNodeMecab);

INSTANTIATE_TYPED_TEST_SUITE_P(MecariNode, PopulateAnalyzerResultTest,
                               JapaneseNodeMecari);

INSTANTIATE_TYPED_TEST_SUITE_P(MecariPronOnlyNode, PopulateAnalyzerResultTest,
                               JapaneseNodeMecariPronOnly);

}  // namespace
}  // namespace mecari
