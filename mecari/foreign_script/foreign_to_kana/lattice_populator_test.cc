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

#include "mecari/foreign_script/foreign_to_kana/lattice_populator.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "absl/status/status_matchers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/detached_buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/foreign_script/foreign_to_kana/g2p_lattice.h"
#include "mecari/foreign_script/foreign_to_kana/tools/g2p_vocabulary_builder.h"
#include "mecari/foreign_script/foreign_to_kana/vocabulary/g2p_vocabulary.h"
#include "mecari/foreign_script/foreign_to_kana/vocabulary/g2p_vocabulary.lite.fbs.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/unicode/grapheme_clusters.h"

namespace mecari::foreign_to_kana {
namespace {

using ::absl_testing::IsOk;
using ::subako_nlp::SplitGraphemeClusters;
using ::testing::ElementsAre;
using ::testing::Not;
using ::testing::UnorderedElementsAre;

TEST(LatticePopulatorHelperTest, IsValidInitialRomajiCharTest) {
  EXPECT_TRUE(IsValidInitialRomajiChar('a'));
  EXPECT_TRUE(IsValidInitialRomajiChar('k'));
  EXPECT_TRUE(IsValidInitialRomajiChar('s'));
  EXPECT_FALSE(IsValidInitialRomajiChar('-'));
}

TEST(LatticePopulatorHelperTest, IsValidFinalRomajiCharTest) {
  // Vowels
  EXPECT_TRUE(IsValidFinalRomajiChar('a'));
  EXPECT_TRUE(IsValidFinalRomajiChar('i'));
  EXPECT_TRUE(IsValidFinalRomajiChar('u'));
  EXPECT_TRUE(IsValidFinalRomajiChar('e'));
  EXPECT_TRUE(IsValidFinalRomajiChar('o'));
  // Special allowed finals
  EXPECT_TRUE(IsValidFinalRomajiChar('-'));
  EXPECT_TRUE(IsValidFinalRomajiChar('.'));
  // Consonants
  EXPECT_FALSE(IsValidFinalRomajiChar('k'));
  EXPECT_FALSE(IsValidFinalRomajiChar('s'));
  EXPECT_FALSE(IsValidFinalRomajiChar('t'));
  EXPECT_FALSE(IsValidFinalRomajiChar('n'));
}

class LatticePopulatorTest : public ::testing::Test {
 protected:
  void SetUpVocab(
      const absl::flat_hash_map<
          std::string, absl::flat_hash_set<std::pair<std::string, float>>>&
          vocab_map) {
    flatbuffers::FlatBufferBuilder vocab_fbb;
    ABSL_ASSERT_OK_AND_ASSIGN(
        flatbuffers::Offset<G2PVocabularyFb> g2p_vocab_offset,
        tools::BuildG2PVocabularyFb(vocab_fbb, vocab_map));
    vocab_fbb.Finish(g2p_vocab_offset);
    vocab_buffer_ = vocab_fbb.Release();

    ABSL_ASSERT_OK_AND_ASSIGN(
        vocabulary_, G2PVocabulary::From(flatbuffers::GetRoot<G2PVocabularyFb>(
                         vocab_buffer_.data())));
  }

  std::vector<std::string> GetNodeSummaries() const {
    std::vector<std::string> node_summaries;
    for (const G2PNode& node : lattice_.each_begin_node()) {
      node_summaries.push_back(absl::StrCat("[", node.begin(), ",", node.end(),
                                            "):", node.romaji()));
    }
    return node_summaries;
  }

  flatbuffers::DetachedBuffer vocab_buffer_;
  std::optional<G2PVocabulary> vocabulary_;
  G2PLattice lattice_;
};

TEST_F(LatticePopulatorTest, InvalidArguments) {
  SetUpVocab({{"a", {{"a", 1.0f}}}});
  // Empty text
  EXPECT_THAT(PopulateLattice(lattice_, "", {}, *vocabulary_), Not(IsOk()));
  // Empty grapheme clusters
  EXPECT_THAT(PopulateLattice(lattice_, "a", {}, *vocabulary_), Not(IsOk()));
}

TEST_F(LatticePopulatorTest, BasicPopulation) {
  SetUpVocab({
      {"c", {{"k", 1.0f}}},
      {"ca", {{"ka", 1.0f}}},
      {"t", {{"to", 1.0f}}},
  });
  absl::string_view text = "cat";
  ABSL_ASSERT_OK_AND_ASSIGN(std::vector<absl::string_view> clusters,
                            SplitGraphemeClusters(text));
  EXPECT_THAT(PopulateLattice(lattice_, text, clusters, *vocabulary_), IsOk());

  // Verify BOS/EOS trie id is set to num_spellings
  const uint32_t num_spellings = vocabulary_->num_spellings();
  EXPECT_EQ(lattice_.bos_node()->grapheme_trie_id, num_spellings);
  EXPECT_EQ(lattice_.eos_node()->grapheme_trie_id, num_spellings);

  // Verify inserted nodes
  EXPECT_THAT(GetNodeSummaries(),
              UnorderedElementsAre("[0,1):k", "[0,2):ka", "[2,3):to"));
}

TEST_F(LatticePopulatorTest, InitialRomajiFiltering) {
  // "-" is invalid at the beginning of a word.
  SetUpVocab({
      {"a", {{"-", 1.0f}, {"a", 1.0f}}},
  });
  absl::string_view text = "a";
  ABSL_ASSERT_OK_AND_ASSIGN(std::vector<absl::string_view> clusters,
                            SplitGraphemeClusters(text));
  EXPECT_THAT(PopulateLattice(lattice_, text, clusters, *vocabulary_), IsOk());

  // "-" should be filtered out because begin_cp == 0.
  EXPECT_THAT(GetNodeSummaries(), ElementsAre("[0,1):a"));
}

TEST_F(LatticePopulatorTest, FinalRomajiFiltering) {
  // "k" is invalid at the end of a word, but "ka" and "n." are valid.
  SetUpVocab({
      {"a", {{"k", 1.0f}, {"ka", 1.0f}, {"n.", 1.0f}}},
  });
  absl::string_view text = "a";
  ABSL_ASSERT_OK_AND_ASSIGN(std::vector<absl::string_view> clusters,
                            SplitGraphemeClusters(text));
  EXPECT_THAT(PopulateLattice(lattice_, text, clusters, *vocabulary_), IsOk());

  // "k" should be filtered out because end_cp == lattice_.size().
  EXPECT_THAT(GetNodeSummaries(), UnorderedElementsAre("[0,1):ka", "[0,1):n."));
}

TEST_F(LatticePopulatorTest, SmallTsuFiltering) {
  SetUpVocab({
      // For "a" (beginning/middle of word "ab"):
      // "a'" has small tsu at the end but it's not at the end of the word
      // (end_cp != lattice_.size()).
      {"a", {{"a'", 1.0f}, {"a", 1.0f}}},
      // For "b" (end of word "ab"):
      // "b'b" has small tsu but not at the back of romaji.
      // "b'" has small tsu at the back of romaji and at the end of the word.
      {"b", {{"b'b", 1.0f}, {"b'", 1.0f}, {"bu", 1.0f}}},
  });
  absl::string_view text = "ab";
  ABSL_ASSERT_OK_AND_ASSIGN(std::vector<absl::string_view> clusters,
                            SplitGraphemeClusters(text));
  EXPECT_THAT(PopulateLattice(lattice_, text, clusters, *vocabulary_), IsOk());

  // "a'" should be filtered out (middle of word).
  // "b'b" should be filtered out (small tsu not at the end of romaji).
  // 'b'' and 'bu' are valid at the end of the word. 'a' is valid at the start.
  EXPECT_THAT(GetNodeSummaries(),
              UnorderedElementsAre("[0,1):a", "[1,2):b'", "[1,2):bu"));
}

TEST_F(LatticePopulatorTest, GraphemeClusterBoundaryFiltering) {
  SetUpVocab({
      {"a", {{"a", 1.0f}}},
      {"ab", {{"abu", 1.0f}}},
  });
  absl::string_view text = "ab";
  // We define "ab" as a single grapheme cluster, so there is no boundary at
  // byte 1 (between a and b).
  std::vector<absl::string_view> clusters = {text};
  EXPECT_THAT(PopulateLattice(lattice_, text, clusters, *vocabulary_), IsOk());

  // "a" (spanning [0,1)) should be filtered out because byte 1 is not a cluster
  // boundary. "ab" (spanning [0,2)) is kept.
  EXPECT_THAT(GetNodeSummaries(), ElementsAre("[0,2):abu"));
}

}  // namespace
}  // namespace mecari::foreign_to_kana
