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

#include "mecari/pitch_accent/japanese_analyzer_with_linear_accent_scorer.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/base_japanese_analyzer.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_lattice_populator_resources.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/pitch_accent/accent_label.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor_config.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.h"
#include "subako_nlp/structured_perceptron/feature_indexer.lite.fbs.h"
#include "subako_nlp/structured_perceptron/mutable_feature_indexer.h"

namespace mecari::japanese {
namespace {

using ::subako_nlp::FeatureIndexerHashFunction;
using ::subako_nlp::MutableFeatureIndexer;

using Node = JapaneseNodeMecari;
using SubNode = JapaneseNodeMecari::value_type;
using Lattice = JapaneseLatticeMecari;

// Exposes the protected PredictEachAccentWithMarkov for testing.
class TestableLinearAccentScorer
    : public JapaneseAnalyzerWithLinearAccentScorer<Lattice> {
 public:
  explicit TestableLinearAccentScorer(
      JapaneseLatticePopulatorResources resources,
      JapaneseAccentFeatureExtractor extractor)
      : BaseJapaneseAnalyzer<Lattice>(resources),
        JapaneseAnalyzerWithLinearAccentScorer<Lattice>(resources,
                                                        std::move(extractor)) {}

  TestableLinearAccentScorer(const TestableLinearAccentScorer&) = delete;
  TestableLinearAccentScorer(TestableLinearAccentScorer&&) = delete;

  absl::Status CallPredictEachAccentWithMarkov(
      Lattice* lattice, const std::vector<Node*>& nodes,
      bool use_oracle_constraints = true) {
    return PredictEachAccentWithMarkov(lattice, nodes, use_oracle_constraints,
                                       /*apply_margin_bonus=*/false,
                                       /*margin_bonus=*/0.0f);
  }
};

// Allocates an AccentLabel with `2*(num_moras+1)` feature vectors, all
// allowed (non-null sentinel).
void SetupAccentLabel(AccentLabel* label, int num_moras, Lattice* lattice) {
  auto& fvs = *label->mutable_feature_vectors();
  fvs.resize(2 * (num_moras + 1));
  for (auto& fv : fvs) {
    fv = AllowedSentinelSpan();
  }
  if (lattice->is_debug()) {
    auto* debug = label->allocate_debug();
    debug->debug_feature_vectors.resize(2 * (num_moras + 1));
  }
}

// Appends a subnode with the given accent label to the node.
void AppendLabeledSubNode(Node* node, AccentLabel* label,
                          absl::string_view pron = "") {
  node->subnodes.push_back(SubNode(pron, {}, label));
}

// Appends a subnode without an accent label (accent_label == nullptr), as
// would happen for silence / punctuation tokens.
void AppendUnlabeledSubNode(Node* node, absl::string_view pron = "") {
  node->subnodes.push_back(SubNode(pron, {}, /*subnode_accent_label=*/nullptr));
}

flatbuffers::FlatBufferBuilder MakeFeatureExtractorConfig(
    uint32_t version = JapaneseAccentFeatureExtractor::kLatestVersion) {
  flatbuffers::FlatBufferBuilder fbb;
  fbb.Finish(CreateJapaneseAccentFeatureExtractorConfig(fbb, version));
  return fbb;
}

TestableLinearAccentScorer MakeScorer(
    const subako_nlp::BaseFeatureIndexer* feature_indexer,
    const JapaneseAccentFeatureExtractorConfig* config = nullptr) {
  JapaneseAccentFeatureExtractor extractor(feature_indexer, config,
                                           /*suffix_word_verbalizer=*/nullptr);
  return TestableLinearAccentScorer({}, std::move(extractor));
}

// Tests that PredictEachAccentWithMarkov correctly assigns predicted accents
// to labeled subnodes when the last subnode of the last node has no
// accent_label (i.e., is a silence/punctuation subnode).
//
// Regression test for the Viterbi backtrace in PredictEachAccentWithMarkov:
// the reverse iterator used during backtrace must skip subnodes without
// accent_label. If it mis-steps, it would either crash (by calling
// set_predicted_accent on a null accent_label) or assign accents to the wrong
// subnode.
TEST(PredictEachAccentWithMarkovTest, TrailingUnlabeledSubnodeIsSkipped) {
  const MutableFeatureIndexer feature_indexer{
      FeatureIndexerHashFunction::XXHASH32};
  TestableLinearAccentScorer scorer = MakeScorer(&feature_indexer);

  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("AB"));

  // node0: one labeled subnode (1 mora)
  // node1: one labeled subnode (1 mora) followed by one unlabeled subnode
  AccentLabel label0, label1;
  SetupAccentLabel(&label0, /*num_moras=*/1, &lattice);
  SetupAccentLabel(&label1, /*num_moras=*/1, &lattice);

  Node node0("A"), node1("B");
  AppendLabeledSubNode(&node0, &label0);
  AppendLabeledSubNode(&node1, &label1);
  AppendUnlabeledSubNode(&node1);  // trailing silence: must not be touched

  std::vector<Node*> nodes = {&node0, &node1};

  // This must not crash (which would happen if the backtrace walked into the
  // unlabeled subnode and called accent_label->set_predicted_accent() on null).
  ABSL_ASSERT_OK(scorer.CallPredictEachAccentWithMarkov(&lattice, nodes));

  // Both labeled subnodes must have a predicted accent assigned.
  EXPECT_TRUE(label0.has_predicted_accent());
  EXPECT_TRUE(label1.has_predicted_accent());

  // The unlabeled subnode must remain untouched.
  EXPECT_EQ(node1.subnodes[1].accent_label, nullptr);
}

// Tests that backtrace works correctly when the first subnode of a middle
// node lacks an accent_label (e.g., a leading silence before a content word).
// The trellis is built only over labeled subnodes; the reverse iterator during
// backtrace must skip the same unlabeled subnodes.
TEST(PredictEachAccentWithMarkovTest,
     LeadingUnlabeledSubnodeInMiddleNodeIsSkipped) {
  const MutableFeatureIndexer feature_indexer{
      FeatureIndexerHashFunction::XXHASH32};
  TestableLinearAccentScorer scorer = MakeScorer(&feature_indexer);

  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("ABC"));

  // node0: labeled subnode
  // node1: unlabeled subnode, then labeled subnode
  // node2: labeled subnode
  AccentLabel label0, label1, label2;
  SetupAccentLabel(&label0, /*num_moras=*/1, &lattice);
  SetupAccentLabel(&label1, /*num_moras=*/1, &lattice);
  SetupAccentLabel(&label2, /*num_moras=*/1, &lattice);

  Node node0("A"), node1("B"), node2("C");
  AppendLabeledSubNode(&node0, &label0);
  AppendUnlabeledSubNode(&node1);  // leading silence in a middle node
  AppendLabeledSubNode(&node1, &label1);
  AppendLabeledSubNode(&node2, &label2);

  std::vector<Node*> nodes = {&node0, &node1, &node2};

  ABSL_ASSERT_OK(scorer.CallPredictEachAccentWithMarkov(&lattice, nodes));

  // All three labeled subnodes must have a predicted accent assigned.
  EXPECT_TRUE(label0.has_predicted_accent());
  EXPECT_TRUE(label1.has_predicted_accent());
  EXPECT_TRUE(label2.has_predicted_accent());

  // The unlabeled subnode must remain untouched.
  EXPECT_EQ(node1.subnodes[0].accent_label, nullptr);
}

// Tests that in debug mode (lattice.is_debug() == true), emission debug
// feature scores are populated on subnodes.
TEST(PredictEachAccentWithMarkovTest, DebugFeatureScoresPopulatedInDebug) {
  MutableFeatureIndexer feature_indexer{FeatureIndexerHashFunction::XXHASH32};
  const auto feat_id = feature_indexer.id("AL:^0:S:A");
  (*feature_indexer.mutable_weight_vector())[feat_id] = 2.5f;

  const auto config_fbb = MakeFeatureExtractorConfig(/*version=*/2);
  const auto* config =
      flatbuffers::GetRoot<JapaneseAccentFeatureExtractorConfig>(
          config_fbb.GetBufferPointer());
  TestableLinearAccentScorer scorer = MakeScorer(&feature_indexer, config);

  Lattice lattice(/*debug=*/true);
  ABSL_ASSERT_OK(lattice.SetText("A"));

  AccentLabel label0;
  SetupAccentLabel(&label0, /*num_moras=*/1, &lattice);
  auto* debug = label0.allocate_debug();
  debug->debug_feature_vectors.resize(label0.feature_vectors_size());
  debug->debug_feature_vectors[1].push_back(
      subako_nlp::DebugFeature{"AL:^0:S:A", 1.0f, feat_id, 0.0f, 0});

  Node node0("A");
  AppendLabeledSubNode(&node0, &label0, "ア");

  std::vector<Node*> nodes = {&node0};

  ABSL_ASSERT_OK(scorer.CallPredictEachAccentWithMarkov(&lattice, nodes));

  ASSERT_EQ(label0.debug_feature_vectors()[1].size(), 1);
  EXPECT_FLOAT_EQ(label0.debug_feature_vectors()[1][0].score, 2.5f);
}

// Tests that for old models prior to version 2 (e.g. version 1 or nullptr
// config), edge feature calculation is skipped during Viterbi search.
TEST(PredictEachAccentWithMarkovTest, EdgeFeaturesSkippedForOldModelVersion) {
  MutableFeatureIndexer feature_indexer{FeatureIndexerHashFunction::XXHASH32};
  const auto edge_id = feature_indexer.id(":state:^0:0");
  (*feature_indexer.mutable_weight_vector())[edge_id] = 2.5f;

  const auto config_fbb = MakeFeatureExtractorConfig(/*version=*/1);
  const auto* config =
      flatbuffers::GetRoot<JapaneseAccentFeatureExtractorConfig>(
          config_fbb.GetBufferPointer());
  TestableLinearAccentScorer scorer = MakeScorer(&feature_indexer, config);

  Lattice lattice(/*debug=*/true);
  ABSL_ASSERT_OK(lattice.SetText("AB"));

  AccentLabel label0, label1;
  SetupAccentLabel(&label0, /*num_moras=*/1, &lattice);
  SetupAccentLabel(&label1, /*num_moras=*/1, &lattice);

  Node node0("A"), node1("B");
  AppendLabeledSubNode(&node0, &label0, "ア");
  AppendLabeledSubNode(&node1, &label1, "イ");

  std::vector<Node*> nodes = {&node0, &node1};

  ABSL_ASSERT_OK(scorer.CallPredictEachAccentWithMarkov(&lattice, nodes));

  EXPECT_TRUE(label0.has_predicted_accent());
  EXPECT_TRUE(label1.has_predicted_accent());
  // Edge weight (2.5f) is ignored in model version 1, so cumulative score is 0.
  EXPECT_FLOAT_EQ(label1.score(), 0.0f);
}

TEST(PredictEachAccentWithMarkovTest, RespectsOracleAccentConstraints) {
  MutableFeatureIndexer feature_indexer{FeatureIndexerHashFunction::XXHASH32};
  // Give ^1 (state 3) a higher emission score on node0, and >1 (state 2,
  // only reachable from ^0, state 1) a high emission score on node1.
  const auto em0_id = feature_indexer.id("AL:^1:S:A");
  (*feature_indexer.mutable_weight_vector())[em0_id] = 5.0f;
  const auto edge_after_id = feature_indexer.id(
      absl::StrCat("3:", JapaneseAccentState::AfterDownPitch().id()));
  (*feature_indexer.mutable_weight_vector())[edge_after_id] = 2.0f;

  const auto config_fbb = MakeFeatureExtractorConfig(/*version=*/2);
  const auto* config =
      flatbuffers::GetRoot<JapaneseAccentFeatureExtractorConfig>(
          config_fbb.GetBufferPointer());
  TestableLinearAccentScorer scorer = MakeScorer(&feature_indexer, config);

  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("AB"));

  AccentLabel label0, label1;
  SetupAccentLabel(&label0, /*num_moras=*/1, &lattice);
  SetupAccentLabel(&label1, /*num_moras=*/1, &lattice);

  subako_nlp::IndexedFloatFeature f0[1] = {{em0_id, 1.0f}};
  label0.set_feature_vector(3, absl::MakeSpan(f0));

  // Constrain node0 to ^0 (begin_group=true, type=0) and node1 to >1
  // (begin_group=false, type=1).
  label0.set_oracle_accent(/*begin_group=*/true, /*type=*/0);
  label1.set_oracle_accent(/*begin_group=*/false, /*type=*/1);

  Node node0("A"), node1("B");
  AppendLabeledSubNode(&node0, &label0, "ア");
  AppendLabeledSubNode(&node1, &label1, "イ");

  std::vector<Node*> nodes = {&node0, &node1};
  ABSL_ASSERT_OK(scorer.CallPredictEachAccentWithMarkov(&lattice, nodes));

  EXPECT_TRUE(label0.predicted_begin_group());
  EXPECT_EQ(label0.predicted_type(), 0);
  EXPECT_FALSE(label1.predicted_begin_group());
  EXPECT_EQ(label1.predicted_type(), 1);
  EXPECT_EQ(node0.subnodes[0].accent(),
            (JapaneseAccentLabel{.phrase_start = true, .type = 0}));
  EXPECT_EQ(node1.subnodes[0].accent(),
            (JapaneseAccentLabel{.phrase_start = false, .type = 1}));
}

TEST(PredictEachAccentWithMarkovTest,
     RecoversFromInvalidOracleSequenceAndUpdatesAccent) {
  MutableFeatureIndexer feature_indexer{FeatureIndexerHashFunction::XXHASH32};
  // Prefer ^1 (state 3) on node1 when recovering from unreachable >1 after ^1.
  const auto edge_to_start1_id = feature_indexer.id("3:3");
  (*feature_indexer.mutable_weight_vector())[edge_to_start1_id] = 4.0f;

  const auto config_fbb = MakeFeatureExtractorConfig(/*version=*/2);
  const auto* config =
      flatbuffers::GetRoot<JapaneseAccentFeatureExtractorConfig>(
          config_fbb.GetBufferPointer());
  TestableLinearAccentScorer scorer = MakeScorer(&feature_indexer, config);

  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("AB"));

  AccentLabel label0, label1;
  SetupAccentLabel(&label0, /*num_moras=*/1, &lattice);
  SetupAccentLabel(&label1, /*num_moras=*/1, &lattice);

  // Set an invalid oracle sequence: ^1 followed by >1 (cannot have a second
  // down-pitch in the same accent phrase).
  label0.set_oracle_accent(/*begin_group=*/true, /*type=*/1);
  label1.set_oracle_accent(/*begin_group=*/false, /*type=*/1);

  Node node0("A"), node1("B");
  AppendLabeledSubNode(&node0, &label0, "ア");
  AppendLabeledSubNode(&node1, &label1, "イ");

  std::vector<Node*> nodes = {&node0, &node1};
  ABSL_ASSERT_OK(scorer.CallPredictEachAccentWithMarkov(&lattice, nodes));

  EXPECT_EQ(node0.subnodes[0].accent(),
            (JapaneseAccentLabel{.phrase_start = true, .type = 1}));
  // >1 is unreachable from ^1, so PredictEachAccentWithMarkov recovers to ^1,
  // and accent() reflects the valid predicted accent.
  EXPECT_EQ(node1.subnodes[0].accent(),
            (JapaneseAccentLabel{.phrase_start = true, .type = 1}));
}

}  // namespace
}  // namespace mecari::japanese
