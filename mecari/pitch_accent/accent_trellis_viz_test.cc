// Copyright 2026 Google LLC.
// Modified 2026 by The Mecari Keihan fork contributors.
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

#include "mecari/pitch_accent/accent_trellis_viz.h"

#include <cstdint>
#include <string>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/pitch_accent/accent_label.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor_config.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.lite.fbs.h"
#include "subako_nlp/structured_perceptron/mutable_feature_indexer.h"

namespace mecari {
namespace {

using ::absl_testing::IsOkAndHolds;
using ::subako_nlp::FeatureIndexerHashFunction;
using ::subako_nlp::MutableFeatureIndexer;
using ::testing::HasSubstr;

using Node = JapaneseNodeMecari;
using SubNode = JapaneseNodeMecari::value_type;
using Lattice = JapaneseLatticeMecari;

void SetupAccentLabel(AccentLabel* label, int num_moras, Lattice* lattice) {
  auto& fvs = *label->mutable_feature_vectors();
  fvs.resize(NumRegularStatesForMoraCount(num_moras));
  for (size_t i = 0; i < fvs.size(); ++i) {
    // As for Tokyo-type models, only high-onset candidates are allowed.
    fvs[i] = DecodeAccentLowOnset(i)
                 ? absl::Span<subako_nlp::IndexedFloatFeature>()
                 : AllowedSentinelSpan();
  }
  if (lattice->is_debug()) {
    auto* debug = label->allocate_debug();
    debug->debug_feature_vectors.resize(
        NumRegularStatesForMoraCount(num_moras));
  }
}

void AppendUnlabeledSubNode(Node* node, absl::string_view pron = "") {
  node->subnodes.push_back(SubNode(pron, {}, /*subnode_accent_label=*/nullptr));
}

flatbuffers::FlatBufferBuilder MakeFeatureExtractorConfig(
    uint32_t version = JapaneseAccentFeatureExtractor::kLatestVersion) {
  flatbuffers::FlatBufferBuilder fbb;
  fbb.Finish(CreateJapaneseAccentFeatureExtractorConfig(fbb, version));
  return fbb;
}

TEST(AccentTrellisToVizJsonTest, ReturnsEmptyWhenNoLabeledSubnodes) {
  MutableFeatureIndexer feature_indexer{FeatureIndexerHashFunction::XXHASH32};
  JapaneseAccentFeatureExtractor extractor(&feature_indexer, /*config=*/nullptr,
                                           /*suffix_word_verbalizer=*/nullptr);

  Node node0("、");
  AppendUnlabeledSubNode(&node0, "pau");
  std::vector<Node*> nodes = {&node0};

  EXPECT_THAT(AccentTrellisToVizJson(nodes, &extractor), IsOkAndHolds(""));
}

TEST(AccentTrellisToVizJsonTest,
     RendersColumnsNodesEdgesTooltipsAndSelectedPath) {
  MutableFeatureIndexer feature_indexer{FeatureIndexerHashFunction::XXHASH32};
  const auto edge_id = feature_indexer.id("^1:0");
  (*feature_indexer.mutable_weight_vector())[edge_id] = 2.5f;
  const auto em_id = feature_indexer.id("AL:^1:S:東京");
  (*feature_indexer.mutable_weight_vector())[em_id] = 3.0f;

  const auto config_fbb = MakeFeatureExtractorConfig(/*version=*/2);
  const auto* config =
      flatbuffers::GetRoot<JapaneseAccentFeatureExtractorConfig>(
          config_fbb.GetBufferPointer());
  JapaneseAccentFeatureExtractor extractor(&feature_indexer, config,
                                           /*suffix_word_verbalizer=*/nullptr);

  Lattice lattice(/*debug=*/true);
  ABSL_ASSERT_OK(lattice.SetText("東京、都"));

  AccentLabel label0, label1;
  SetupAccentLabel(&label0, /*num_moras=*/1, &lattice);
  SetupAccentLabel(&label1, /*num_moras=*/1, &lattice);

  // Set emission feature for ^1 (dense index 5) on label0.
  subako_nlp::IndexedFloatFeature f0[1] = {{em_id, 1.0f}};
  label0.set_feature_vector(EncodeAccentLabel(/*phrase_start=*/true, 1),
                            absl::MakeSpan(f0));
  label0.mutable_debug()
      ->debug_feature_vectors[EncodeAccentLabel(/*phrase_start=*/true, 1)]
      .push_back(
          subako_nlp::DebugFeature{"AL:^1:S:東京", 1.0f, em_id, 0.0f, 0});

  uint8_t lex0[] = {0};
  uint8_t lex1[] = {1};
  Node node0("東京"), node_pau("、"), node1("都");
  node0.subnodes.push_back(SubNode("ア", absl::MakeSpan(lex0), &label0));
  AppendUnlabeledSubNode(&node_pau, "pau");
  node1.subnodes.push_back(SubNode("イ", absl::MakeSpan(lex1), &label1));

  std::vector<Node*> nodes = {&node0, &node_pau, &node1};

  ABSL_ASSERT_OK_AND_ASSIGN(const std::string json,
                            AccentTrellisToVizJson(nodes, &extractor));
  EXPECT_FALSE(json.empty());

  // Column headers for the two labeled subnodes ("東京_0" = 4 code points,
  // "都_1" = 3 code points), skipping the unlabeled pause node.
  EXPECT_THAT(json, HasSubstr("\"text\":\"東京_0都_1\""));
  EXPECT_THAT(json, HasSubstr("\"begin\":0,\"end\":4"));
  EXPECT_THAT(json, HasSubstr("\"begin\":4,\"end\":7"));

  // Candidate node labels and emission feature tooltip.
  EXPECT_THAT(json, HasSubstr("^ア! (^1)\\n3.00"));
  EXPECT_THAT(json, HasSubstr("3.00\\tAL:^1:S:東京\\t1\\t"));
  EXPECT_THAT(json, HasSubstr("\"cssClasses\":[\"selected\"]"));

  // Edge transition labels and tooltips.
  EXPECT_THAT(json, HasSubstr("edge transition [state"));
}

TEST(AccentTrellisToVizJsonTest,
     RespectsOracleAccentConstraintsAndMarksOtherStatesDisallowed) {
  MutableFeatureIndexer feature_indexer{FeatureIndexerHashFunction::XXHASH32};
  // Give ^1 (dense index 5) a higher emission score on label0 than ^0 (dense
  // index 1).
  const auto em_id = feature_indexer.id("AL:^1:S:東京");
  (*feature_indexer.mutable_weight_vector())[em_id] = 10.0f;

  const auto config_fbb = MakeFeatureExtractorConfig(/*version=*/2);
  const auto* config =
      flatbuffers::GetRoot<JapaneseAccentFeatureExtractorConfig>(
          config_fbb.GetBufferPointer());
  JapaneseAccentFeatureExtractor extractor(&feature_indexer, config,
                                           /*suffix_word_verbalizer=*/nullptr);

  Lattice lattice(/*debug=*/true);
  ABSL_ASSERT_OK(lattice.SetText("東京都"));

  AccentLabel label0, label1;
  SetupAccentLabel(&label0, /*num_moras=*/1, &lattice);
  SetupAccentLabel(&label1, /*num_moras=*/1, &lattice);

  subako_nlp::IndexedFloatFeature f0[1] = {{em_id, 1.0f}};
  label0.set_feature_vector(EncodeAccentLabel(/*phrase_start=*/true, 1),
                            absl::MakeSpan(f0));

  // Constrain label0 to ^0 (begin_group=true, type=0) via markup.
  label0.set_oracle_accent(/*begin_group=*/true, /*type=*/0);

  Node node0("東京"), node1("都");
  node0.subnodes.push_back(SubNode("ア", {}, &label0));
  node1.subnodes.push_back(SubNode("イ", {}, &label1));

  std::vector<Node*> nodes = {&node0, &node1};
  ABSL_ASSERT_OK_AND_ASSIGN(const std::string json,
                            AccentTrellisToVizJson(nodes, &extractor));

  // ^0 in column 0 is selected despite ^1 having a higher emission score
  // (10.0), and ^1 is marked disallowed.
  EXPECT_THAT(
      json,
      HasSubstr("\"label\":\"^ア (^0)\\n0.00\",\"tooltip\":\"ア [state 1 (^0)]"
                "\\nemission: 0.00\\ncumulative: 0.00\\noracle: ^0\","
                "\"cssClasses\":[\"selected\"]"));
  EXPECT_THAT(
      json,
      HasSubstr(
          "\"label\":\"^ア! (^1)\\n10.00\",\"tooltip\":\"ア [state 3 (^1)]"
          "\\nemission: 10.00\\ncumulative: 10.00\\noracle: ^0\","
          "\"cssClasses\":[\"disallowed\"]"));
}

}  // namespace
}  // namespace mecari
