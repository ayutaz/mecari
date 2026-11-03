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

#ifndef MECARI_TESTING_MOCK_FEATURE_EXTRACTOR_H_
#define MECARI_TESTING_MOCK_FEATURE_EXTRACTOR_H_

#include <vector>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/types/span.h"
#include "gmock/gmock.h"
#include "mecari/japanese_feature_extractor.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.h"
#include "subako_nlp/structured_perceptron/testing/null_feature_indexer.h"

namespace mecari {

template <typename LatticeT>
class MockFeatureExtractor {
 public:
  MockFeatureExtractor() : feature_indexer_(&null_feature_indexer_) {}
  explicit MockFeatureExtractor(
      const subako_nlp::BaseFeatureIndexer* feature_indexer)
      : feature_indexer_(feature_indexer) {}

  MOCK_METHOD(absl::Status, PopulateFeatureVector,
              (const JapaneseFeatureExtractorGlobalAnalysis&, LatticeT* lattice,
               typename LatticeT::value_type* node),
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
    ABSL_ASSIGN_OR_RETURN(
        auto* feature, lattice->mutable_allocator()
                           ->template New<subako_nlp::IndexedFloatFeature>(1));
    const subako_nlp::IndexedFloatFeature::IndexType id =
        node->end() - node->begin() - 1;
    feature[0] = {id, 1.0};
    node->feature_vector = absl::MakeSpan(feature, 1);
    return absl::OkStatus();
  }

 private:
  subako_nlp::NullFeatureIndexer null_feature_indexer_;
  const subako_nlp::BaseFeatureIndexer* feature_indexer_;
};

class NullAccentFeatureExtractor : public JapaneseAccentFeatureExtractor {
 public:
  NullAccentFeatureExtractor()
      : JapaneseAccentFeatureExtractor(&indexer_, nullptr, nullptr) {}
  ~NullAccentFeatureExtractor() override = default;
  absl::Status status() const final { return absl::OkStatus(); }
  absl::Status PopulateAccentLabelFeatures(
      JapaneseLatticeMecari* lattice,
      const std::vector<JapaneseNodeMecari*>& nodes) const final {
    return absl::OkStatus();
  }

 private:
  subako_nlp::NullFeatureIndexer indexer_;
};

}  // namespace mecari

#endif  // MECARI_TESTING_MOCK_FEATURE_EXTRACTOR_H_
