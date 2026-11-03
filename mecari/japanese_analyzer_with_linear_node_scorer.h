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

#ifndef MECARI_JAPANESE_ANALYZER_WITH_LINEAR_NODE_SCORER_H_
#define MECARI_JAPANESE_ANALYZER_WITH_LINEAR_NODE_SCORER_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_set.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/strings/string_view.h"
#include "gloop/util/status/ret_check.h"
#include "mecari/analyzer_diagnostics.h"
#include "mecari/base_japanese_analyzer.h"
#include "mecari/japanese_feature_extractor.h"
#include "mecari/japanese_lattice_populator_resources.h"
#include "mecari/path_constraint.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/text_lattice/ambiguity_calculator.h"
#include "subako_nlp/text_lattice/text_lattice.h"
#include "subako_nlp/text_lattice/viterbi_decoder.h"

namespace mecari {

// `FeatureExtractor` is usually `JapaneseFeatureExtractor`.
// It is a template parameter for testing (to be able to mock it).
template <typename LatticeT,
          typename FeatureExtractor = JapaneseFeatureExtractor>
class JapaneseAnalyzerWithLinearNodeScorer
    : public virtual BaseJapaneseAnalyzer<LatticeT> {
 public:
  using typename BaseJapaneseAnalyzer<LatticeT>::lattice_type;
  using typename BaseJapaneseAnalyzer<LatticeT>::NodeT;

  JapaneseAnalyzerWithLinearNodeScorer(
      JapaneseLatticePopulatorResources japanese_lattice_populator_resources,
      FeatureExtractor japanese_feature_extractor)
      : BaseJapaneseAnalyzer<LatticeT>(
            std::move(japanese_lattice_populator_resources)),
        owned_japanese_feature_extractor_(
            std::move(japanese_feature_extractor)),
        japanese_feature_extractor_(&*owned_japanese_feature_extractor_) {}

  JapaneseAnalyzerWithLinearNodeScorer(
      JapaneseLatticePopulatorResources japanese_lattice_populator_resources,
      const FeatureExtractor* japanese_feature_extractor)
      : BaseJapaneseAnalyzer<LatticeT>(
            std::move(japanese_lattice_populator_resources)),
        japanese_feature_extractor_(japanese_feature_extractor) {}

  JapaneseAnalyzerWithLinearNodeScorer(
      JapaneseAnalyzerWithLinearNodeScorer&& other) noexcept
      : BaseJapaneseAnalyzer<LatticeT>(std::move(other)),
        owned_japanese_feature_extractor_(
            std::move(other.owned_japanese_feature_extractor_)),
        japanese_feature_extractor_(other.japanese_feature_extractor_) {
    if (owned_japanese_feature_extractor_.has_value())
      japanese_feature_extractor_ = &*owned_japanese_feature_extractor_;
  }

  ~JapaneseAnalyzerWithLinearNodeScorer() override = default;

  using BaseJapaneseAnalyzer<LatticeT>::PopulateNodes;
  using BaseJapaneseAnalyzer<LatticeT>::PrepareForFindBestPath;

  uint32_t feature_extractor_version() const {
    return japanese_feature_extractor_->version();
  }

  absl::Status PrepareForFindBestPath(
      absl::string_view sentence, LatticeT* lattice,
      AnalyzerDiagnostics* diagnostics) const override {
    ABSL_RETURN_IF_ERROR(this->PopulateNodes(sentence, lattice, diagnostics));
    ABSL_RETURN_IF_ERROR(PopulateFeatureVector(lattice));
    return PopulateScore(lattice);
  }

  absl::Status PrepareForFindBestPath(
      const AnnotatedSentence& sentence, LatticeT* lattice,
      TextDictionary* unknown_tokens,
      AnalyzerDiagnostics* diagnostics) const override {
    ABSL_RETURN_IF_ERROR(
        this->PopulateNodes(sentence, lattice, unknown_tokens, diagnostics));
    ABSL_RETURN_IF_ERROR(PopulateFeatureVector(lattice, diagnostics));
    return PopulateScore(lattice);
  }

  // Populates score to each node in `lattice`.
  absl::Status PopulateScore(LatticeT* lattice) const {
    RET_CHECK(lattice != nullptr);
    RET_CHECK(lattice->IsAvailable());

    lattice->bos_node()->score = 0.0;
    lattice->eos_node()->score = 0.0;
    lattice->bos_node()->backtrace_score = 0.0;

    const auto* feature_indexer = japanese_feature_extractor_->indexer();
    for (auto& node : lattice->each_begin_node()) {
      if (!lattice->IsNodeAllowed(&node) || node.feature_vector.empty()) {
        node.score = 0.0;
        continue;
      }

      // Compute word/pron score.
      node.score = feature_indexer->Dot(node.feature_vector);

      // Record individual feature scores when in debug mode.
      if (lattice->is_debug()) {
        if (auto* dfvec = lattice->find_debug_feature_vector(&node);
            dfvec != nullptr) {
          for (subako_nlp::DebugFeature& df : *dfvec) {
            df.score = feature_indexer->Score(df.index, df.value);
          }
        }
      }
    }
    return absl::OkStatus();
  }

  // Populates feature vector to each node in `lattice`.
  absl::Status PopulateFeatureVector(
      LatticeT* lattice, AnalyzerDiagnostics* diagnostics = nullptr) const {
    using ::subako_nlp::AmbiguousSpansRange;
    using ::subako_nlp::UnreachableNodes;

    RET_CHECK(lattice != nullptr);
    RET_CHECK(lattice->IsAvailable());

    // Performance optimization: only populate features for ambiguous spans.
    const absl::flat_hash_set<const NodeT*> unreachable_nodes =
        UnreachableNodes(*lattice);
    auto ambiguous_spans = AmbiguousSpansRange(*lattice, &unreachable_nodes);
    if (ambiguous_spans.empty()) return absl::OkStatus();
    auto feature_analysis =
        japanese_feature_extractor_->AnalyzeLattice(lattice, diagnostics);
    for (const auto& [begin, end] : ambiguous_spans) {
      for (auto& node : lattice->each_begin_node_in(begin, end)) {
        if (!lattice->IsNodeAllowed(&node)) continue;
        ABSL_RETURN_IF_ERROR(japanese_feature_extractor_->PopulateFeatureVector(
            feature_analysis, lattice, &node));
      }
    }

    return absl::OkStatus();
  }

  std::vector<NodeT*> FindBestPath(const LatticeT& lattice) const override {
    if (!lattice.annotation_mismatch_allowed() &&
        !lattice.sentence_path_constraint().empty()) {
      return ::mecari::DecodeWithPathConstraintSearch(
          lattice,
          [](const NodeT&, const NodeT& rnode) { return rnode.score; });
    }
    return decoder_.Decode(lattice);
  }

  std::vector<std::vector<NodeT*>> NBest(
      const LatticeT& lattice, std::size_t nbest_size) const override {
    return decoder_.NBest(lattice, nbest_size);
  }

 protected:
  std::optional<FeatureExtractor> owned_japanese_feature_extractor_;
  const FeatureExtractor* japanese_feature_extractor_;

 private:
  ::subako_nlp::TextLatticeViterbiDecoder<LatticeT> decoder_ =
      ::subako_nlp::TextLatticeViterbiDecoder<LatticeT>(
          [](const NodeT& lnode, const NodeT& rnode) { return rnode.score; });
};

}  // namespace mecari

#endif  // MECARI_JAPANESE_ANALYZER_WITH_LINEAR_NODE_SCORER_H_
