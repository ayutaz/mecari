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

#ifndef MECARI_JAPANESE_ANALYZER_WITH_LINEAR_NODE_SCORER_FOR_TRAIN_H_
#define MECARI_JAPANESE_ANALYZER_WITH_LINEAR_NODE_SCORER_FOR_TRAIN_H_

#include <cstdint>
#include <optional>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/types/span.h"
#include "gloop/util/status/ret_check.h"
#include "mecari/base_japanese_analyzer.h"
#include "mecari/japanese_analyzer_with_linear_node_scorer.h"
#include "mecari/japanese_annotation_populator.h"
#include "mecari/japanese_feature_extractor.h"
#include "mecari/japanese_lattice_populator_resources.h"
#include "mecari/span.h"
#include "subako_nlp/structured_perceptron/feature.h"

namespace mecari {

// For training linear node scorer
template <typename LatticeT,
          typename FeatureExtractor = JapaneseFeatureExtractor>
class JapaneseAnalyzerWithLinearNodeScorerForTrain
    : public JapaneseAnalyzerWithLinearNodeScorer<LatticeT, FeatureExtractor> {
 public:
  using typename BaseJapaneseAnalyzer<LatticeT>::NodeT;

  JapaneseAnalyzerWithLinearNodeScorerForTrain(
      JapaneseLatticePopulatorResources japanese_lattice_populator_resources,
      const FeatureExtractor* japanese_feature_extractor)
      : BaseJapaneseAnalyzer<LatticeT>(japanese_lattice_populator_resources),
        JapaneseAnalyzerWithLinearNodeScorer<LatticeT, FeatureExtractor>(
            {}, japanese_feature_extractor) {}

  using JapaneseAnalyzerWithLinearNodeScorer<LatticeT,
                                             FeatureExtractor>::PopulateNodes;

  void PopulateScoreWithMarginBonus(LatticeT* lattice) const {
    // Same as `PopulateScore` but skips `PARTIAL_NODE` and debug feature vector
    // population.
    lattice->bos_node()->score = 0.0;
    lattice->eos_node()->score = 0.0;
    lattice->bos_node()->backtrace_score = 0.0;
    const auto* feature_indexer = this->japanese_feature_extractor_->indexer();
    for (auto& node : lattice->each_begin_node()) {
      if (!lattice->IsNodeAllowed(&node) ||
          node.has_attribute(NodeT::PARTIAL_NODE)) {
        node.score = 0.0;
        continue;
      }
      node.score = feature_indexer->Dot(node.feature_vector);
    }

    if (margin_bonus_ == 0.0) return;

    // Adding bonus to non-oracle node.
    for (auto& node : lattice->each_begin_node())
      if (node.has_attribute(NodeT::MARGIN_BONUS_NODE))
        node.score += margin_bonus_ * (node.end() - node.begin());
  }

  // Same as `PopulateFeatureVector` but does not populate feature vectors for
  // `PARTIAL` nodes.
  absl::Status PopulateFeatureVectorsForTrain(LatticeT* lattice) const {
    const auto feature_analysis =
        this->japanese_feature_extractor_->AnalyzeLattice(lattice);
    for (auto& node : lattice->each_begin_node()) {
      if (!lattice->IsNodeAllowed(&node) ||
          node.has_attribute(NodeT::PARTIAL_NODE))
        continue;
      ABSL_RETURN_IF_ERROR(
          this->japanese_feature_extractor_->PopulateFeatureVector(
              feature_analysis, lattice, &node));
    }
    return absl::OkStatus();
  }

  // Sort feature vectors for better cache locality (for dot product).
  void SortFeatureVectorsForTrain(LatticeT* lattice) const {
    for (auto& node : lattice->each_begin_node()) {
      if (!lattice->IsNodeAllowed(&node) ||
          node.has_attribute(NodeT::PARTIAL_NODE))
        continue;
      if (!node.feature_vector.empty()) {
        absl::c_sort(node.feature_vector,
                     [](const subako_nlp::IndexedFloatFeature& a,
                        const subako_nlp::IndexedFloatFeature& b) {
                       return a.index < b.index;
                     });
      }
    }
  }

  void set_margin_bonus(float v) { margin_bonus_ = v; }
  float margin_bonus() const { return margin_bonus_; }

  void set_feature_extractor(const FeatureExtractor* feature_extractor) {
    this->owned_japanese_feature_extractor_ = std::nullopt;
    this->japanese_feature_extractor_ = feature_extractor;
  }

  // Adds PARTIAL_NODE annotation to the nodes in `span`.
  // if multiple oracle paths exist in this span.
  // Visible for testing.
  static absl::Status MaybeAddPartialAttribute(LatticeT* lattice, Span span) {
    const int size = span.size_ws();
    RET_CHECK_GT(size, 0);

    // cands[i] store the number of possible paths to reach `i`.
    std::vector<std::uint32_t> cands(size + 1, 0);
    cands[0] = 1;

    // Uses DP to fill cands.
    for (int i = span.begin_ws; i < span.end; ++i) {
      for (const auto* rnode : lattice->begin_nodes(i)) {
        // We assume LITERAL nodes came either from annotation or from matching
        // a wildcard in a COMPOUND and do not count it towards candidates.
        // This means 山 in {吉田123山:よしだ*やま} won't be marked as partial.
        if (rnode->end() > span.end ||
            rnode->has_attribute(NodeT::INVALID_NODE) ||
            rnode->has_attribute(NodeT::LITERAL_NODE))
          continue;
        cands[rnode->end() - span.begin_ws] += cands[i - span.begin_ws];
      }
    }

    // There is only one path to reach `end_pos`.
    if (cands[size] <= 1) return absl::OkStatus();

    for (int i = span.begin_ws; i < span.end; ++i) {
      for (auto* rnode : lattice->begin_nodes(i)) {
        if (rnode->end() > span.end ||
            cands[rnode->end() - span.begin_ws] <= 1 ||
            rnode->has_attribute(NodeT::INVALID_NODE))
          continue;
        rnode->add_attribute(NodeT::PARTIAL_NODE);
      }
    }

    return absl::OkStatus();
  }

 protected:
  absl::Status PopulateNodes(JapaneseAnnotationPopulator<LatticeT>
                                 annotation_populator) const override {
    ABSL_RETURN_IF_ERROR(annotation_populator.Populate(/*copy_text=*/true));
    return MarkPartialNodes(annotation_populator.mutable_lattice(),
                            annotation_populator.token_spans());
  }

 private:
  // If the span [span.begin_ws, span.end] are still ambiguous
  // due to the partial annotation, sets PARTIAL_NODE attribute in order
  // to stop populating gradient from these ambiguous nodes.
  absl::Status MarkPartialNodes(LatticeT* lattice,
                                absl::Span<const Span> token_spans) const {
    for (const auto& span : token_spans)
      ABSL_RETURN_IF_ERROR(MaybeAddPartialAttribute(lattice, span));
    return absl::OkStatus();
  }
  float margin_bonus_ = 0.25;
};

}  // namespace mecari

#endif  // MECARI_JAPANESE_ANALYZER_WITH_LINEAR_NODE_SCORER_FOR_TRAIN_H_
