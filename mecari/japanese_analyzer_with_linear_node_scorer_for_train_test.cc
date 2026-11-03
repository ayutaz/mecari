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

#include "mecari/japanese_analyzer_with_linear_node_scorer_for_train.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/span.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {

using Node = JapaneseNodeMecari;
using Lattice = JapaneseLatticeMecari;

TEST(JapaneseAnalyzerWithLinearNodeScorerForTrain,
     MaybeAddPartialAttributeTest) {
  Lattice lattice;
  ABSL_EXPECT_OK(lattice.SetText("abc"));

  Node* node[8] = {nullptr};
  node[0] = lattice.Insert(0, 1);
  node[1] = lattice.Insert(1, 2);
  node[2] = lattice.Insert(2, 3);

  auto clear = [&lattice]() {
    for (auto& n : lattice.each_begin_node())
      n.remove_attribute(Node::PARTIAL_NODE);
  };

  {
    ABSL_EXPECT_OK(
        JapaneseAnalyzerWithLinearNodeScorerForTrain<
            Lattice>::MaybeAddPartialAttribute(&lattice, Span::Build(0, 0, 3)));
    EXPECT_FALSE(node[0]->has_attribute(Node::PARTIAL_NODE));
    clear();
  }

  {
    node[3] = lattice.Insert(2, 3);
    ABSL_EXPECT_OK(
        JapaneseAnalyzerWithLinearNodeScorerForTrain<
            Lattice>::MaybeAddPartialAttribute(&lattice, Span::Build(0, 0, 3)));
    EXPECT_FALSE(node[0]->has_attribute(Node::PARTIAL_NODE));
    clear();
  }

  {
    node[3]->add_attribute(Node::INVALID_NODE);
    ABSL_EXPECT_OK(
        JapaneseAnalyzerWithLinearNodeScorerForTrain<
            Lattice>::MaybeAddPartialAttribute(&lattice, Span::Build(0, 0, 3)));
    EXPECT_FALSE(node[0]->has_attribute(Node::PARTIAL_NODE));
    clear();
  }

  {
    node[0]->add_attribute(Node::INVALID_NODE);
    node[1]->add_attribute(Node::INVALID_NODE);
    node[2]->add_attribute(Node::INVALID_NODE);
    node[4] = lattice.Insert(0, 3);
    ABSL_EXPECT_OK(
        JapaneseAnalyzerWithLinearNodeScorerForTrain<
            Lattice>::MaybeAddPartialAttribute(&lattice, Span::Build(0, 0, 3)));
    EXPECT_FALSE(node[0]->has_attribute(Node::PARTIAL_NODE));
    clear();
  }
}

}  // namespace mecari
