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

#include "mecari/trainer.h"

#include <cstddef>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/analyzer_diagnostics.h"
#include "mecari/corpus.pb.h"
#include "mecari/japanese_analyzer_linear_for_train.h"
#include "mecari/japanese_feature_extractor.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_lattice_populator_resources.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/lexicon/builder/japanese_dictionary_builder.h"
#include "mecari/lexicon/japanese_lexicon.h"
#include "mecari/pron_type.h"
#include "mecari/testing/parse_text_proto.h"
#include "mecari/trainer_common.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/structured_perceptron/evaluation.pb.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.h"
#include "subako_nlp/structured_perceptron/feature_indexer.lite.fbs.h"
#include "subako_nlp/structured_perceptron/mutable_feature_indexer.h"

namespace mecari {
namespace {

using ::mecari::ParseTextProtoOrDie;
using ::testing::_;
using ::testing::Invoke;

absl::StatusOr<std::vector<JapaneseNodeMecari*>> MakeTestNodes(
    JapaneseLatticeMecari* lattice) {
  ABSL_RETURN_IF_ERROR(lattice->SetText("abc"));

  std::vector<JapaneseNodeMecari*> node(6);
  node[0] = lattice->Insert(0, 1);
  node[1] = lattice->Insert(0, 2);
  node[2] = lattice->Insert(0, 2);
  node[3] = lattice->Insert(1, 2);
  node[4] = lattice->Insert(1, 3);
  node[5] = lattice->Insert(2, 3);

  for (subako_nlp::IndexedFloatFeature::IndexType i = 0; i < node.size(); ++i) {
    ABSL_ASSIGN_OR_RETURN(
        auto* feature, lattice->mutable_allocator()
                           ->template New<subako_nlp::IndexedFloatFeature>(1));
    feature[0] = {i, 1.0};
    node[i]->feature_vector = absl::MakeSpan(feature, 1);
  }

  return node;
}

TEST(TrainerTest, GetGradientVectorTest) {
  JapaneseLatticeMecari lattice;

  ABSL_ASSERT_OK_AND_ASSIGN(auto node, MakeTestNodes(&lattice));

  subako_nlp::IndexedFloatFeatureVector result;

  const auto get_gradient_vector =
      [](const std::vector<JapaneseNodeMecari*>& oracle,
         const std::vector<JapaneseNodeMecari*>& predicted,
         subako_nlp::IndexedFloatFeatureVector* grad) {
        StructuredLearningInstance<>::GetGradientVector(oracle, predicted,
                                                        grad);
      };

  get_gradient_vector({node[0]}, {node[0]}, &result);
  EXPECT_TRUE(result.empty());

  get_gradient_vector({node[0]}, {node[1]}, &result);
  result.Sort();
  EXPECT_EQ("0:1 1:-1", result.ToString());

  get_gradient_vector({node[0]}, {node[0], node[1]}, &result);
  EXPECT_EQ("1:-1", result.ToString());

  get_gradient_vector({node[0], node[2]}, {node[0], node[1]}, &result);
  result.Sort();
  EXPECT_EQ("1:-1 2:1", result.ToString());

  get_gradient_vector({node[0], node[1], node[2]}, {node[3], node[4], node[5]},
                      &result);
  result.Sort();
  EXPECT_EQ("0:1 1:1 2:1 3:-1 4:-1 5:-1", result.ToString());

  node[0]->add_attribute(JapaneseNodeMecari::PARTIAL_NODE);
  node[1]->add_attribute(JapaneseNodeMecari::PARTIAL_NODE);

  get_gradient_vector({node[0]}, {node[0]}, &result);
  EXPECT_TRUE(result.empty());

  get_gradient_vector({node[0]}, {node[1]}, &result);
  EXPECT_TRUE(result.empty());

  get_gradient_vector({node[0], node[2]}, {node[1], node[2]}, &result);
  EXPECT_TRUE(result.empty());

  get_gradient_vector({node[0], node[2]}, {node[1], node[3]}, &result);
  result.Sort();
  EXPECT_EQ("2:1 3:-1", result.ToString());
}

TEST(TrainerTest, EvaluateTest) {
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK_AND_ASSIGN(auto node, MakeTestNodes(&lattice));

  subako_nlp::evaluation::ConfusionMatrix result;

  auto check_result = [&result](int exact, int true_positive,
                                int false_negative, int false_positive) {
    EXPECT_EQ(exact, result.exact());
    EXPECT_EQ(true_positive, result.true_positive());
    EXPECT_EQ(false_negative, result.false_negative());
    EXPECT_EQ(false_positive, result.false_positive());
    EXPECT_EQ(0, result.true_negative());
  };

  TrainerSharedTransientBuffer transient;
  const auto evaluate = [&transient](
                            const std::vector<JapaneseNodeMecari*>& oracle,
                            const std::vector<JapaneseNodeMecari*>& predicted,
                            subako_nlp::evaluation::ConfusionMatrix* cmatrix) {
    return StructuredLearningInstance<>::Evaluate(oracle, predicted, cmatrix,
                                                  &transient);
  };

  evaluate({node[0]}, {node[0]}, &result);
  check_result(1, 1, 0, 0);

  evaluate({node[0]}, {node[1]}, &result);
  check_result(0, 0, 1, 1);

  evaluate({node[0]}, {node[0], node[1]}, &result);
  check_result(0, 1, 0, 1);

  evaluate({node[0], node[1]}, {node[0]}, &result);
  check_result(0, 1, 1, 0);

  evaluate({node[0], node[2]}, {node[0], node[1]}, &result);
  check_result(0, 1, 1, 1);

  evaluate({node[0], node[1], node[2]}, {node[3], node[4], node[5]}, &result);
  check_result(0, 0, 3, 3);

  node[0]->add_attribute(JapaneseNodeMecari::PARTIAL_NODE);
  node[1]->add_attribute(JapaneseNodeMecari::PARTIAL_NODE);

  evaluate({node[0]}, {node[0]}, &result);
  check_result(1, 0, 0, 0);

  evaluate({node[0]}, {node[1]}, &result);
  check_result(1, 0, 0, 0);

  evaluate({node[0]}, {node[2]}, &result);
  check_result(0, 0, 0, 1);

  evaluate({node[2]}, {node[0]}, &result);
  check_result(0, 0, 1, 0);

  evaluate({node[0], node[2]}, {node[1], node[2]}, &result);
  check_result(1, 1, 0, 0);
}

namespace {

template <typename LatticeT>
class MockFeatureExtractor {
 public:
  explicit MockFeatureExtractor(
      const subako_nlp::BaseFeatureIndexer* feature_indexer)
      : feature_indexer_(feature_indexer) {}

  MOCK_METHOD(absl::Status, PopulateFeatureVector,
              (const JapaneseFeatureExtractorGlobalAnalysis&, LatticeT*,
               typename LatticeT::value_type*),
              (const));

  absl::Status status() const { return absl::OkStatus(); }

  const subako_nlp::BaseFeatureIndexer* indexer() const {
    return feature_indexer_;
  }

  JapaneseFeatureExtractorGlobalAnalysis AnalyzeLattice(
      LatticeT* lattice, AnalyzerDiagnostics* diagnostics = nullptr) const {
    return JapaneseFeatureExtractorGlobalAnalysis{};
  }

  absl::Status PopulateFeatureVectorConcrete(
      const JapaneseFeatureExtractorGlobalAnalysis&, LatticeT* lattice,
      typename LatticeT::value_type* node) const {
    static const auto* const kMap =
        new absl::flat_hash_map<absl::string_view,
                                subako_nlp::IndexedFloatFeature::IndexType>{
            {"あ", 0},   {"あい", 1}, {"い", 2},
            {"いう", 3}, {"う", 4},   {"あいう", 5}};
    ABSL_ASSIGN_OR_RETURN(
        auto* feature, lattice->mutable_allocator()
                           ->template New<subako_nlp::IndexedFloatFeature>(1));
    feature[0] = {kMap->find(node->surface())->second, 1.0f};
    node->feature_vector = absl::MakeSpan(feature, 1);
    return absl::OkStatus();
  }

 private:
  const subako_nlp::BaseFeatureIndexer* feature_indexer_;
};

}  // namespace

TEST(TrainerTest, InstanceTest) {
  JapaneseDictionaryBuilder builder;

  ABSL_EXPECT_OK(builder.Add("あ", "あ"));
  ABSL_EXPECT_OK(builder.Add("あい", "あべ"));
  ABSL_EXPECT_OK(builder.Add("い", "べ"));
  ABSL_EXPECT_OK(builder.Add("いう", "べし"));
  ABSL_EXPECT_OK(builder.Add("う", "し"));
  ABSL_EXPECT_OK(builder.Add("あいう", "あべし"));
  flatbuffers::FlatBufferBuilder fbb;
  ABSL_ASSERT_OK_AND_ASSIGN(auto dic_data_offset, builder.Build(&fbb));
  ABSL_ASSERT_OK_AND_ASSIGN(
      const auto lexicon,
      HamlexJapaneseLexicon::From(
          flatbuffers::GetTemporaryPointer(fbb, dic_data_offset)));

  subako_nlp::MutableFeatureIndexer fi{
      subako_nlp::FeatureIndexerHashFunction::XXHASH32};
  auto* w = fi.mutable_weight_vector();
  w->resize(6, -0.01);
  (*w)[5] = 1.0;  // "あいう"

  const MockFeatureExtractor<JapaneseLatticeMecari> mock_fe(&fi);
  EXPECT_CALL(mock_fe, PopulateFeatureVector(_, _, _))
      .Times(6)
      .WillRepeatedly(Invoke(
          &mock_fe, &MockFeatureExtractor<
                        JapaneseLatticeMecari>::PopulateFeatureVectorConcrete));

  const JapaneseAnalyzerLinearForTrain<
      JapaneseLatticeMecari, MockFeatureExtractor<JapaneseLatticeMecari>>
      analyzer(
          JapaneseLatticePopulatorResources{&lexicon, nullptr, nullptr, nullptr,
                                            nullptr, PronType::kProns},
          &mock_fe, nullptr);

  const AnnotatedSentence oracle = ParseTextProtoOrDie(R"doc(
     tokens { surface: "あ" pron_parts { pron: "あ" } }
     tokens { surface: "い" pron_parts { pron: "べ" } }
     tokens { surface: "う" pron_parts { pron: "し" } }
)doc");

  TrainerSharedTransientBuffer transient;
  auto shared_data = StructuredLearningInstanceSharedData{
      /*populate_best_path_features=*/true, &transient};

  JapaneseLatticeMecari lattice;
  TextDictionary unknown_tokens;
  TrainerLatticeBuilder lattice_builder(&analyzer);
  ABSL_ASSERT_OK(lattice_builder.Build(oracle, lattice, &unknown_tokens));

  StructuredLearningInstance inst(/*is_test=*/false, analyzer, oracle,
                                  std::move(lattice), /*shard_id=*/0,
                                  &shared_data, /*instance_index=*/0);
  inst.ThreadSafeInit();
  auto result = inst.Decode(*fi.mutable_weight_vector());
  result.gradient.Sort();

  EXPECT_EQ("0:1 2:1 4:1 5:-1", result.gradient.ToString());
  EXPECT_EQ(4.0, result.loss);
  EXPECT_EQ(0, result.cmatrix.exact());
  EXPECT_EQ(0, result.cmatrix.true_positive());
  EXPECT_EQ(3, result.cmatrix.false_negative());
  EXPECT_EQ(1, result.cmatrix.false_positive());
  EXPECT_EQ(0, result.cmatrix.true_negative());
}

TEST(TrainerTest, LatticeBuilderSkipAllocateFeatureVectorsTest) {
  JapaneseDictionaryBuilder builder;
  ABSL_EXPECT_OK(builder.Add("あ", "あ"));
  flatbuffers::FlatBufferBuilder fbb;
  ABSL_ASSERT_OK_AND_ASSIGN(auto dic_data_offset, builder.Build(&fbb));
  ABSL_ASSERT_OK_AND_ASSIGN(
      const auto lexicon,
      HamlexJapaneseLexicon::From(
          flatbuffers::GetTemporaryPointer(fbb, dic_data_offset)));

  subako_nlp::MutableFeatureIndexer fi{
      subako_nlp::FeatureIndexerHashFunction::XXHASH32};
  const MockFeatureExtractor<JapaneseLatticeMecari> mock_fe(&fi);
  const JapaneseAnalyzerLinearForTrain<
      JapaneseLatticeMecari, MockFeatureExtractor<JapaneseLatticeMecari>>
      analyzer(
          JapaneseLatticePopulatorResources{&lexicon, nullptr, nullptr, nullptr,
                                            nullptr, PronType::kProns},
          &mock_fe, nullptr);

  const AnnotatedSentence oracle = ParseTextProtoOrDie(R"doc(
     tokens { surface: "あ" pron_parts { pron: "あ" } }
)doc");

  JapaneseLatticeMecari lattice;
  TextDictionary unknown_tokens;
  TrainerLatticeBuilder lattice_builder(&analyzer,
                                        /*populate_best_path_features=*/true);
  ABSL_ASSERT_OK(lattice_builder.Build(oracle, lattice, &unknown_tokens));
  for (const auto& node : lattice.each_begin_node()) {
    EXPECT_TRUE(node.feature_vector.empty());
  }
}

TEST(TrainerTest, ParallelLatticeBuilderAssignsShardIdTest) {
  JapaneseDictionaryBuilder builder;
  ABSL_EXPECT_OK(builder.Add("あ", "あ"));
  flatbuffers::FlatBufferBuilder fbb;
  ABSL_ASSERT_OK_AND_ASSIGN(auto dic_data_offset, builder.Build(&fbb));
  ABSL_ASSERT_OK_AND_ASSIGN(
      const auto lexicon,
      HamlexJapaneseLexicon::From(
          flatbuffers::GetTemporaryPointer(fbb, dic_data_offset)));

  subako_nlp::MutableFeatureIndexer fi{
      subako_nlp::FeatureIndexerHashFunction::XXHASH32};
  const MockFeatureExtractor<JapaneseLatticeMecari> mock_fe(&fi);
  using Analyzer = JapaneseAnalyzerLinearForTrain<
      JapaneseLatticeMecari, MockFeatureExtractor<JapaneseLatticeMecari>>;
  const Analyzer analyzer(
      JapaneseLatticePopulatorResources{&lexicon, nullptr, nullptr, nullptr,
                                        nullptr, PronType::kProns},
      &mock_fe, nullptr);

  TrainingCorpus corpus;
  *corpus.add_sentences() = ParseTextProtoOrDie(R"doc(
     tokens { surface: "あ" pron_parts { pron: "あ" } }
  )doc");
  *corpus.add_sentences() = ParseTextProtoOrDie(R"doc(
     tokens { surface: "あ" pron_parts { pron: "あ" } }
  )doc");

  TextDictionary unknown_tokens;
  ParallelTrainerLatticeBuilder<Analyzer> parallel_builder(2, &analyzer);
  ABSL_ASSERT_OK(
      parallel_builder.Build(corpus, &unknown_tokens,
                             [&](std::size_t i, JapaneseLatticeMecari&& lattice,
                                 std::size_t shard_id) -> absl::Status {
                               EXPECT_LT(shard_id, 2);
                               return absl::OkStatus();
                             }));
}

}  // namespace
}  // namespace mecari
