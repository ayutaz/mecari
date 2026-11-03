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

#include "mecari/base_japanese_lattice.h"

#include <utility>
#include <vector>

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/base_japanese_node.h"
#include "mecari/lexicon/japanese_dictionary_tag.h"
#include "mecari/semiotic/japanese_semiotic_type.h"
#include "mecari/testing/lattice.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using Node = BaseJapaneseNode<BaseJapaneseSubNode>;
using Allocator = BaseJapaneseLatticeAllocator<Node>;
class Lattice : public BaseJapaneseLattice<Lattice, Node, Allocator> {};

TEST(BaseJapaneseLatticeTest, SetTextTest) {
  Lattice lattice;

  EXPECT_EQ(0, lattice.size());
  EXPECT_EQ(0, lattice.utf8_size());

  ABSL_EXPECT_OK(lattice.SetText(""));
  EXPECT_EQ(0, lattice.size());
  EXPECT_EQ(0, lattice.utf8_size());
  EXPECT_EQ("", lattice.utf8_text());

  ABSL_EXPECT_OK(lattice.SetText("test"));
  EXPECT_EQ(4, lattice.size());
  EXPECT_EQ(4, lattice.utf8_size());
  EXPECT_EQ("test", lattice.utf8_text());
  EXPECT_EQ("test", lattice.slice(0));
  EXPECT_EQ("est", lattice.slice(1));
  EXPECT_EQ("st", lattice.slice(2));
  EXPECT_EQ("t", lattice.slice(3));
  EXPECT_EQ("t", lattice.utf8_code_point(0));
  EXPECT_EQ("e", lattice.utf8_code_point(1));
  EXPECT_EQ("s", lattice.utf8_code_point(2));
  EXPECT_EQ("t", lattice.utf8_code_point(3));
  EXPECT_EQ("", lattice.slice(0, 0));
  EXPECT_EQ("t", lattice.slice(0, 1));
  EXPECT_EQ("te", lattice.slice(0, 2));
  EXPECT_EQ("tes", lattice.slice(0, 3));
  EXPECT_EQ("test", lattice.slice(0, 4));
  EXPECT_EQ("", lattice.slice(1, 1));
  EXPECT_EQ("e", lattice.slice(1, 2));
  EXPECT_EQ("es", lattice.slice(1, 3));
  EXPECT_EQ("est", lattice.slice(1, 4));
  EXPECT_EQ("", lattice.slice(2, 2));
  EXPECT_EQ("s", lattice.slice(2, 3));
  EXPECT_EQ("st", lattice.slice(2, 4));
  EXPECT_EQ("", lattice.slice(3, 3));
  EXPECT_EQ("t", lattice.slice(3, 4));

  const Node* bos = lattice.bos_node();
  const Node* eos = lattice.eos_node();
  EXPECT_EQ(bos, lattice.end_nodes(0).front());
  EXPECT_EQ(eos, lattice.begin_nodes(4).front());

  ABSL_EXPECT_OK(lattice.SetText("テストab"));
  EXPECT_EQ(5, lattice.size());
  EXPECT_EQ(11, lattice.utf8_size());
  EXPECT_EQ("テストab", lattice.utf8_text());
  EXPECT_EQ("テストab", lattice.slice(0));
  EXPECT_EQ("ストab", lattice.slice(1));
  EXPECT_EQ("トab", lattice.slice(2));
  EXPECT_EQ("ab", lattice.slice(3));
  EXPECT_EQ("b", lattice.slice(4));
  EXPECT_EQ("テ", lattice.utf8_code_point(0));
  EXPECT_EQ("ス", lattice.utf8_code_point(1));
  EXPECT_EQ("ト", lattice.utf8_code_point(2));
  EXPECT_EQ("a", lattice.utf8_code_point(3));
  EXPECT_EQ("b", lattice.utf8_code_point(4));
  EXPECT_EQ("テ", lattice.slice(0, 1));
  EXPECT_EQ("ス", lattice.slice(1, 2));
  EXPECT_EQ("ト", lattice.slice(2, 3));
  EXPECT_EQ("a", lattice.slice(3, 4));
  EXPECT_EQ("b", lattice.slice(4, 5));
  EXPECT_EQ("テスト", lattice.slice(0, 3));
  EXPECT_EQ("スト", lattice.slice(1, 3));

  lattice.Clear();
  EXPECT_EQ(0, lattice.size());
  EXPECT_EQ(0, lattice.utf8_size());
}

TEST(BaseJapaneseLatticeTest, InsertTest) {
  Lattice lattice;
  ABSL_EXPECT_OK(lattice.SetText("ABあい"));

  Node* node[7];
  node[0] = lattice.Insert(0, 1);
  node[1] = lattice.Insert(1, 2);
  node[2] = lattice.Insert(2, 3);
  node[3] = lattice.Insert(3, 4);
  node[4] = lattice.Insert(0, 2);
  node[5] = lattice.Insert(1, 3);
  node[6] = lattice.Insert(2, 4);

  EXPECT_EQ("A", node[0]->surface());
  EXPECT_EQ("B", node[1]->surface());
  EXPECT_EQ("あ", node[2]->surface());
  EXPECT_EQ("い", node[3]->surface());
  EXPECT_EQ("AB", node[4]->surface());
  EXPECT_EQ("Bあ", node[5]->surface());
  EXPECT_EQ("あい", node[6]->surface());

  EXPECT_EQ("A", node[0]->surface());
  EXPECT_EQ("B", node[1]->surface());
  EXPECT_EQ("あ", node[2]->surface());
  EXPECT_EQ("い", node[3]->surface());
  EXPECT_EQ("AB", node[4]->surface());
  EXPECT_EQ("Bあ", node[5]->surface());
  EXPECT_EQ("あい", node[6]->surface());

  EXPECT_EQ(0, node[0]->begin());
  EXPECT_EQ(1, node[1]->begin());
  EXPECT_EQ(2, node[2]->begin());
  EXPECT_EQ(3, node[3]->begin());
  EXPECT_EQ(0, node[4]->begin());
  EXPECT_EQ(1, node[5]->begin());
  EXPECT_EQ(2, node[6]->begin());

  EXPECT_EQ(1, node[0]->end());
  EXPECT_EQ(2, node[1]->end());
  EXPECT_EQ(3, node[2]->end());
  EXPECT_EQ(4, node[3]->end());
  EXPECT_EQ(2, node[4]->end());
  EXPECT_EQ(3, node[5]->end());
  EXPECT_EQ(4, node[6]->end());

  EXPECT_EQ(2, lattice.begin_nodes(0).size());
  EXPECT_EQ(2, lattice.begin_nodes(1).size());
  EXPECT_EQ(2, lattice.begin_nodes(2).size());
  EXPECT_EQ(1, lattice.begin_nodes(3).size());
  EXPECT_EQ(1, lattice.begin_nodes(4).size());  // EOS

  EXPECT_EQ(1, lattice.end_nodes(0).size());  // BOS
  EXPECT_EQ(1, lattice.end_nodes(1).size());
  EXPECT_EQ(2, lattice.end_nodes(2).size());
  EXPECT_EQ(2, lattice.end_nodes(3).size());
  EXPECT_EQ(2, lattice.end_nodes(4).size());

  EXPECT_EQ(node[0], lattice.begin_nodes(0)[0]);
  EXPECT_EQ(node[4], lattice.begin_nodes(0)[1]);
  EXPECT_EQ(node[1], lattice.begin_nodes(1)[0]);
  EXPECT_EQ(node[5], lattice.begin_nodes(1)[1]);
  EXPECT_EQ(node[2], lattice.begin_nodes(2)[0]);
  EXPECT_EQ(node[6], lattice.begin_nodes(2)[1]);
  EXPECT_EQ(node[3], lattice.begin_nodes(3)[0]);
  EXPECT_EQ(lattice.eos_node(), lattice.begin_nodes(4)[0]);

  EXPECT_EQ(lattice.bos_node(), lattice.end_nodes(0)[0]);
  EXPECT_EQ(node[0], lattice.end_nodes(1)[0]);
  EXPECT_EQ(node[1], lattice.end_nodes(2)[0]);
  EXPECT_EQ(node[4], lattice.end_nodes(2)[1]);
  EXPECT_EQ(node[2], lattice.end_nodes(3)[0]);
  EXPECT_EQ(node[5], lattice.end_nodes(3)[1]);
  EXPECT_EQ(node[3], lattice.end_nodes(4)[0]);
  EXPECT_EQ(node[6], lattice.end_nodes(4)[1]);
}

TEST(BaseJapaneseLatticeTest, HasNodeTest) {
  Lattice lattice;
  ABSL_EXPECT_OK(lattice.SetText("abc"));

  Node* node[7];
  node[0] = lattice.Insert(0, 1);
  node[1] = lattice.Insert(0, 2);
  node[2] = lattice.Insert(0, 2);
  node[3] = lattice.Insert(1, 2);
  node[4] = lattice.Insert(1, 3);
  node[5] = lattice.Insert(2, 3);

  {
    auto v = GetNodes(lattice, 0, 1);
    EXPECT_TRUE(lattice.HasNode(0, 1));
    EXPECT_EQ(1, v.size());
    EXPECT_EQ(node[0], v[0]);
  }

  {
    auto v = GetNodes(lattice, 0, 2);
    EXPECT_TRUE(lattice.HasNode(0, 2));
    EXPECT_EQ(2, v.size());
    EXPECT_EQ(node[1], v[0]);
    EXPECT_EQ(node[2], v[1]);
  }

  {
    auto v = GetNodes(lattice, 0, 3);
    EXPECT_FALSE(lattice.HasNode(0, 3));
    EXPECT_EQ(0, v.size());
  }

  {
    auto v = GetNodes(lattice, 1, 2);
    EXPECT_TRUE(lattice.HasNode(1, 2));
    EXPECT_EQ(1, v.size());
    EXPECT_EQ(node[3], v[0]);
  }
}

TEST(BaseJapaneseLatticeTest, CloneNodeTest) {
  Lattice lattice;
  ABSL_EXPECT_OK(lattice.SetText(" B"));
  Node* b = lattice.Insert(0, 1, 2);
  b->add_attribute(Node::UNK_NODE);
  b->add_tag(JapaneseDictionaryTag::VERBATIM);
  b->semiotic_type = JapaneseSemioticType::DECIMAL;
  Node* b_clone = lattice.CloneNode(b);
  EXPECT_EQ(b->surface(), b_clone->surface());
  EXPECT_TRUE(b->has_attribute(Node::UNK_NODE));
  EXPECT_TRUE(b->has_tag(JapaneseDictionaryTag::VERBATIM));
  EXPECT_EQ(b->semiotic_type, b_clone->semiotic_type);
}

TEST(BaseJapaneseLatticeTest, annotation_mismatch_allowed) {
  Lattice lattice;
  EXPECT_FALSE(lattice.annotation_mismatch_allowed());

  lattice.set_annotation_mismatch_allowed(true);
  EXPECT_TRUE(lattice.annotation_mismatch_allowed());

  lattice.set_annotation_mismatch_allowed(false);
  EXPECT_FALSE(lattice.annotation_mismatch_allowed());
}

TEST(BaseJapaneseLatticeTest, AllocatorTest) {
  Lattice lattice;
  Allocator allocator;
  lattice.SetAllocator(&allocator);
  EXPECT_EQ(&allocator, lattice.mutable_allocator());
}

TEST(BaseJapaneseLatticeTest, SkipWhitespacesTest) {
  Lattice lattice;
  ABSL_EXPECT_OK(lattice.SetText("AB  C\t D EF"));
  EXPECT_EQ(11, lattice.size());
  EXPECT_EQ(0, lattice.SkipWhitespaces(0));    // A
  EXPECT_EQ(1, lattice.SkipWhitespaces(1));    // B
  EXPECT_EQ(4, lattice.SkipWhitespaces(2));    // ' '
  EXPECT_EQ(4, lattice.SkipWhitespaces(3));    // ' '
  EXPECT_EQ(4, lattice.SkipWhitespaces(4));    // C
  EXPECT_EQ(7, lattice.SkipWhitespaces(5));    // '\t'
  EXPECT_EQ(7, lattice.SkipWhitespaces(6));    // ' '
  EXPECT_EQ(7, lattice.SkipWhitespaces(7));    // D
  EXPECT_EQ(9, lattice.SkipWhitespaces(8));    // ' '
  EXPECT_EQ(9, lattice.SkipWhitespaces(9));    // E
  EXPECT_EQ(10, lattice.SkipWhitespaces(10));  // F

  EXPECT_EQ(0, lattice.SkipWhitespacesBackward(0));    // A
  EXPECT_EQ(1, lattice.SkipWhitespacesBackward(1));    // B
  EXPECT_EQ(1, lattice.SkipWhitespacesBackward(2));    // ' '
  EXPECT_EQ(1, lattice.SkipWhitespacesBackward(3));    // ' '
  EXPECT_EQ(4, lattice.SkipWhitespacesBackward(4));    // C
  EXPECT_EQ(4, lattice.SkipWhitespacesBackward(5));    // '\t'
  EXPECT_EQ(4, lattice.SkipWhitespacesBackward(6));    // ' '
  EXPECT_EQ(7, lattice.SkipWhitespacesBackward(7));    // D
  EXPECT_EQ(7, lattice.SkipWhitespacesBackward(8));    // ' '
  EXPECT_EQ(9, lattice.SkipWhitespacesBackward(9));    // E
  EXPECT_EQ(10, lattice.SkipWhitespacesBackward(10));  // F
}

TEST(BaseJapaneseLatticeTest, Utf8ByteOffsetsTest) {
  Lattice lattice;
  ABSL_EXPECT_OK(lattice.SetText(" Google テスト"));

  Node* node = nullptr;

  // " Google"
  node = lattice.Insert(0, 7);
  EXPECT_EQ(0, lattice.utf8_offset_begin(*node));
  EXPECT_EQ(1, lattice.utf8_offset_begin_excluding_leading_whitespace(*node));
  EXPECT_EQ(7, lattice.utf8_offset_end(*node));

  // "Google"
  node = lattice.Insert(1, 7);
  EXPECT_EQ(1, lattice.utf8_offset_begin(*node));
  EXPECT_EQ(1, lattice.utf8_offset_begin_excluding_leading_whitespace(*node));
  EXPECT_EQ(7, lattice.utf8_offset_end(*node));

  // " テスト"
  node = lattice.Insert(7, 11);
  EXPECT_EQ(7, lattice.utf8_offset_begin(*node));
  EXPECT_EQ(8, lattice.utf8_offset_begin_excluding_leading_whitespace(*node));
  EXPECT_EQ(17, lattice.utf8_offset_end(*node));  // 7+3*3+1

  // "テスト"
  node = lattice.Insert(8, 11);
  EXPECT_EQ(8, lattice.utf8_offset_begin(*node));
  EXPECT_EQ(8, lattice.utf8_offset_begin_excluding_leading_whitespace(*node));
  EXPECT_EQ(17, lattice.utf8_offset_end(*node));
}

TEST(BaseJapaneseLatticeTest, FindLongestSemioticNodeBeginAtTest) {
  Lattice lattice;
  ABSL_EXPECT_OK(lattice.SetText("1/3"));

  Node* node = nullptr;
  node = lattice.Insert(0, 3);
  EXPECT_EQ(nullptr, lattice.FindLongestSemioticNodeBeginAt(0));

  node = lattice.Insert(0, 1);
  node->semiotic_type = JapaneseSemioticType::INTEGER;
  EXPECT_EQ(node, lattice.FindLongestSemioticNodeBeginAt(0));

  node = lattice.Insert(0, 3);
  node->semiotic_type = JapaneseSemioticType::FRACTION;
  EXPECT_EQ(node, lattice.FindLongestSemioticNodeBeginAt(0));
}

TEST(BaseJapaneseLatticeTest, DeleteNodesTest) {
  Lattice lattice;
  ABSL_EXPECT_OK(lattice.SetText("abc"));
  const std::vector<Node*> nodes = {
      {lattice.Insert(0, 1), lattice.Insert(0, 2), lattice.Insert(0, 3),
       lattice.Insert(1, 2), lattice.Insert(1, 3), lattice.Insert(2, 3)}};
  lattice.DeleteNodes(std::move(nodes));
  EXPECT_EQ(lattice.DebugString(), "");
}

TEST(BaseJapaneseLatticeTest, BoudnaryConstraintTest) {
  Lattice lattice;
  ABSL_EXPECT_OK(lattice.SetText("abc"));
  EXPECT_EQ(Lattice::BOUNDARY_SPLIT, lattice.GetBoundaryConstraint(0));
  EXPECT_EQ(Lattice::BOUNDARY_ANY, lattice.GetBoundaryConstraint(1));
  EXPECT_EQ(Lattice::BOUNDARY_ANY, lattice.GetBoundaryConstraint(2));
  EXPECT_EQ(Lattice::BOUNDARY_SPLIT, lattice.GetBoundaryConstraint(3));

  lattice.SetBoundaryConstraint(1, Lattice::BOUNDARY_JOIN);
  lattice.SetBoundaryConstraint(2, Lattice::BOUNDARY_SPLIT);
  EXPECT_EQ(Lattice::BOUNDARY_SPLIT, lattice.GetBoundaryConstraint(0));
  EXPECT_EQ(Lattice::BOUNDARY_JOIN, lattice.GetBoundaryConstraint(1));
  EXPECT_EQ(Lattice::BOUNDARY_SPLIT, lattice.GetBoundaryConstraint(2));
  EXPECT_EQ(Lattice::BOUNDARY_SPLIT, lattice.GetBoundaryConstraint(3));
}

TEST(BaseJapaneseLatticeTest, RemoveNodesWithInvalidBoundaryTest) {
  Lattice lattice;
  ABSL_EXPECT_OK(lattice.SetText("abc"));

  const std::vector<Node*> nodes = {
      {lattice.Insert(0, 1), lattice.Insert(0, 2), lattice.Insert(0, 3),
       lattice.Insert(1, 2), lattice.Insert(1, 3), lattice.Insert(2, 3)}};

  lattice.SetBoundaryConstraint(1, Lattice::BOUNDARY_JOIN);
  lattice.SetBoundaryConstraint(2, Lattice::BOUNDARY_SPLIT);
  lattice.RemoveNodesWithInvalidBoundary();

  EXPECT_TRUE(nodes[0]->has_attribute(Node::INVALID_NODE));
  EXPECT_FALSE(nodes[1]->has_attribute(Node::INVALID_NODE));
  EXPECT_TRUE(nodes[2]->has_attribute(Node::INVALID_NODE));
  EXPECT_TRUE(nodes[3]->has_attribute(Node::INVALID_NODE));
  EXPECT_TRUE(nodes[4]->has_attribute(Node::INVALID_NODE));
  EXPECT_FALSE(nodes[5]->has_attribute(Node::INVALID_NODE));
}

}  // namespace
}  // namespace mecari
