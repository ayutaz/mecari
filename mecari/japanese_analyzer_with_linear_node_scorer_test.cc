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

#include "mecari/japanese_analyzer_with_linear_node_scorer.h"

#include "absl/status/status_matchers.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_lattice_populator_resources.h"
#include "mecari/lexicon/builder/japanese_dictionary_builder.h"
#include "mecari/lexicon/japanese_lexicon.h"
#include "mecari/pron_type.h"
#include "mecari/testing/mock_feature_extractor.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/structured_perceptron/feature_indexer.lite.fbs.h"
#include "subako_nlp/structured_perceptron/mutable_feature_indexer.h"

namespace mecari {
namespace {

using ::testing::_;
using ::testing::Invoke;

#define EXPECT_NOT_OK(expression) \
  EXPECT_THAT(expression, ::testing::Not(::absl_testing::IsOk()))

TEST(JapaneseAnalyzerWithLinearNodeScorerTest, PopulateScoreTest) {
  const subako_nlp::MutableFeatureIndexer feature_indexer{
      subako_nlp::FeatureIndexerHashFunction::XXHASH32};
  EXPECT_EQ(0, feature_indexer.id("a"));
  EXPECT_EQ(1, feature_indexer.id("b"));
  EXPECT_EQ(2, feature_indexer.id("c"));

  auto* w = feature_indexer.mutable_weight_vector();
  EXPECT_EQ(3, w->size());
  (*w)[0] = 1.0;
  (*w)[1] = 2.0;
  (*w)[2] = 3.0;

  JapaneseDictionaryBuilder builder;
  ABSL_EXPECT_OK(builder.Add("a", "あ"));
  flatbuffers::FlatBufferBuilder fbb;
  ABSL_ASSERT_OK_AND_ASSIGN(auto dic_data_offset, builder.Build(&fbb));

  ABSL_ASSERT_OK_AND_ASSIGN(
      const auto lexicon,
      HamlexJapaneseLexicon::From(
          flatbuffers::GetTemporaryPointer(fbb, dic_data_offset)));
  const MockFeatureExtractor<JapaneseLatticeMecari> mock_fe{&feature_indexer};
  const JapaneseAnalyzerWithLinearNodeScorer<
      JapaneseLatticeMecari, MockFeatureExtractor<JapaneseLatticeMecari>>
      analyzer(
          JapaneseLatticePopulatorResources{&lexicon, nullptr, nullptr, nullptr,
                                            nullptr, PronType::kProns},
          &mock_fe);

  JapaneseLatticeMecari lattice;

  EXPECT_NOT_OK(analyzer.PopulateFeatureVector(nullptr));
  EXPECT_NOT_OK(analyzer.PopulateScore(nullptr));
  EXPECT_NOT_OK(analyzer.PopulateFeatureVector(&lattice));
  EXPECT_NOT_OK(analyzer.PopulateScore(&lattice));

  ABSL_EXPECT_OK(lattice.SetText("abcd"));
  lattice.Insert(0, 1);
  lattice.Insert(1, 2);
  lattice.Insert(2, 3);
  lattice.Insert(0, 2);
  lattice.Insert(1, 3);
  lattice.Insert(0, 3);
  lattice.Insert(3, 4);  // Unambiguous span.

  EXPECT_CALL(mock_fe, PopulateFeatureVector(_, _, _))
      .Times(6)
      .WillRepeatedly(Invoke(
          &mock_fe, &MockFeatureExtractor<
                        JapaneseLatticeMecari>::PopulateFeatureVectorConcrete));

  ABSL_ASSERT_OK(analyzer.PopulateFeatureVector(&lattice));
  ABSL_ASSERT_OK(analyzer.PopulateScore(&lattice));

  EXPECT_EQ(0.0, lattice.bos_node()->score);
  EXPECT_EQ(0.0, lattice.eos_node()->score);

  for (const auto& node : lattice.each_begin_node_in(0, 3)) {
    const float expected = static_cast<float>(node.end() - node.begin());
    EXPECT_NEAR(expected, node.score, 0.0001);
  }

  // This node is unambiguous, so its score should be 0.
  EXPECT_EQ(lattice.begin_nodes(3)[0]->score, 0);
}

}  // namespace
}  // namespace mecari
