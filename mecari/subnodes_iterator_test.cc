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

#include "mecari/subnodes_iterator.h"

#include <iterator>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/base_japanese_node.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::testing::ElementsAre;

using Node = BaseJapaneseNode<BaseJapaneseSubNode>;

static_assert(std::bidirectional_iterator<SubNodesIterator<Node*>>);
static_assert(std::bidirectional_iterator<ReverseSubNodesIterator<Node*>>);
static_assert(
    std::bidirectional_iterator<ReverseSubNodesIterator<const Node* const>>);

template <typename Range>
std::vector<absl::string_view> CollectProns(const Range& range) {
  std::vector<absl::string_view> result;
  for (const auto& subnode : range) result.push_back(subnode.pron());
  return result;
}

TEST(SubNodesIteratorTest, ForwardIteratorTest) {
  Node node0;
  node0.set_prons({{"a"}, {"b"}});
  Node node1;
  node1.set_prons({{"c"}, {"d"}, {"e"}});
  Node node2;
  node2.set_prons({{"f"}});
  std::vector<Node*> nodes = {&node0, &node1, &node2};
  EXPECT_THAT(CollectProns(MakeSubNodesRange(absl::MakeSpan(nodes))),
              ElementsAre("a", "b", "c", "d", "e", "f"));
  EXPECT_THAT(CollectProns(MakeSubNodesRange(absl::MakeSpan(nodes), 1, 1)),
              ElementsAre("b", "c", "d", "e", "f"));
  EXPECT_THAT(CollectProns(
                  MakeSubNodesRange(absl::MakeSpan(nodes).subspan(0, 2), 1, 2)),
              ElementsAre("b", "c", "d"));
}

TEST(SubNodesIteratorTest, ReverseIteratorTest) {
  Node node0;
  node0.set_prons({{"a"}, {"b"}});
  Node node1;
  node1.set_prons({{"c"}, {"d"}, {"e"}});
  Node node2;
  node2.set_prons({{"f"}});
  std::vector<Node*> nodes = {&node0, &node1, &node2};
  EXPECT_THAT(CollectProns(MakeReverseSubNodesRange(absl::MakeSpan(nodes))),
              ElementsAre("f", "e", "d", "c", "b", "a"));
  EXPECT_THAT(
      CollectProns(MakeReverseSubNodesRange(absl::MakeSpan(nodes), 1, 1)),
      ElementsAre("f", "e", "d", "c", "b"));
  EXPECT_THAT(CollectProns(MakeReverseSubNodesRange(
                  absl::MakeSpan(nodes).subspan(0, 2), 1, 2)),
              ElementsAre("d", "c", "b"));
}

}  // namespace
}  // namespace mecari
