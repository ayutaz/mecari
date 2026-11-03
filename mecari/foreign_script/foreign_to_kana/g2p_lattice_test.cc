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

#include "mecari/foreign_script/foreign_to_kana/g2p_lattice.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/text_lattice/viterbi_decoder.h"

namespace mecari::foreign_to_kana {
namespace {

using ::testing::Not;

TEST(G2PLatticeTest, IsValidEdgeTest) {
  // "br" is invalid in Romaji.
  EXPECT_FALSE(IsValidEdge("b", "ru"));

  // Valid transitions
  EXPECT_TRUE(IsValidEdge("s", "u"));
  EXPECT_TRUE(IsValidEdge("n", "d"));
}

struct TestG2PNode {
  std::string romaji_str;
  uint32_t begin_val;

  absl::string_view romaji() const { return romaji_str; }
  uint32_t begin() const { return begin_val; }
};

MATCHER(PathIsValid, negation ? "path is invalid" : "path is valid") {
  RomajiPrefix prefix;
  for (int i = static_cast<int>(arg.size()) - 1; i >= 0; --i) {
    ::subako_nlp::TextLatticeViterbiPathLink<TestG2PNode, RomajiPrefix> link{
        nullptr, nullptr, prefix};
    std::optional<RomajiPrefix> next_prefix =
        G2PPathConstraintTransition<TestG2PNode>(
            &arg[i],
            ::subako_nlp::TextLatticeViterbiPathToEnd<TestG2PNode,
                                                      RomajiPrefix>(&link));
    if (!next_prefix.has_value()) {
      *result_listener << "transition failed at index " << i
                       << " (node romaji: \"" << arg[i].romaji()
                       << "\", begin: " << arg[i].begin()
                       << ") with accumulated prefix: \"" << prefix.view()
                       << "\"";
      return false;
    }
    prefix = *next_prefix;
  }
  return true;
}

TEST(G2PPathConstraintTransitionTest, ValidSimplePath) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"s", 0},
                  {"u", 1},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, InvalidSimplePath) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"b", 0},
                  {"r", 1},
                  {"u", 2},
              }),
              Not(PathIsValid()));
}

TEST(G2PPathConstraintTransitionTest, ValidLongerPathPruning) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"saku", 0},
                  {"rani", 4},
                  {"ha", 8},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, ValidPathWithMaxBufSize) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"k", 0},
                  {"akasata", 1},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, InvalidLongPathPruningFailure) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"saku", 0},
                  {"rani", 4},
                  {"bha", 8},
              }),
              Not(PathIsValid()));
}

TEST(G2PPathConstraintTransitionTest, ValidFunyu) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"fu", 0},
                  {"nyu", 2},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, ValidKikiFunyu) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"kiki", 0},
                  {"fu", 4},
                  {"nyu", 6},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, ValidFunyuFunyu) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"fu", 0},
                  {"nyu", 2},
                  {"fu", 5},
                  {"nyu", 7},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, ValidRyaRya) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"rya", 0},
                  {"rya", 3},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, ValidAshikka) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"a", 0},
                  {"shi", 1},
                  {"k", 4},
                  {"ka", 5},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, ValidAtTaTa) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"at", 0},
                  {"ta-ta", 2},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, ValidKikiAtTaTa) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"kiki", 0},
                  {"at", 4},
                  {"ta-ta", 6},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, ValidKaNDotA) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"ka", 0},
                  {"n", 2},
                  {".", 3},
                  {"a", 4},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, ValidFisshumanDot) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"f", 0},
                  {"i", 1},
                  {"ss", 2},
                  {"hu", 3},
                  {"m", 4},
                  {"a", 5},
                  {"n.", 6},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, ValidSshuSshu) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"ss", 0},
                  {"hu", 3},
                  {"ss", 4},
                  {"hu", 6},
                  {"ss", 8},
                  {"hu", 10},
              }),
              PathIsValid());
}

TEST(G2PPathConstraintTransitionTest, ValidEkkusuWanEkkusu) {
  EXPECT_THAT((std::vector<TestG2PNode>{
                  {"ekkusu", 0},
                  {"wan.", 1},
                  {"ekkusu", 4},
              }),
              PathIsValid());
}

}  // namespace
}  // namespace mecari::foreign_to_kana
