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

#ifndef MECARI_PITCH_ACCENT_TRAIN_JAPANESE_ANALYZER_WITH_LINEAR_ACCENT_SCORER_FOR_TRAIN_H_
#define MECARI_PITCH_ACCENT_TRAIN_JAPANESE_ANALYZER_WITH_LINEAR_ACCENT_SCORER_FOR_TRAIN_H_

#include <optional>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/strings/string_view.h"
#include "mecari/analyzer_diagnostics.h"
#include "mecari/base_japanese_analyzer.h"
#include "mecari/japanese_lattice_populator_resources.h"
#include "mecari/japanese_moras.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "mecari/pitch_accent/japanese_allowed_accent_labels.h"
#include "mecari/pitch_accent/japanese_analyzer_with_linear_accent_scorer.h"
#include "subako_nlp/structured_perceptron/feature.h"

namespace mecari {

template <typename LatticeT>
class JapaneseAnalyzerWithLinearAccentScorerForTrain
    : public JapaneseAnalyzerWithLinearAccentScorer<LatticeT> {
 public:
  using typename JapaneseAnalyzerWithLinearAccentScorer<LatticeT>::NodeT;
  using typename JapaneseAnalyzerWithLinearAccentScorer<LatticeT>::SubNodeT;

  JapaneseAnalyzerWithLinearAccentScorerForTrain(
      JapaneseLatticePopulatorResources japanese_lattice_populator_resources,
      const JapaneseAccentFeatureExtractor* japanese_accent_feature_extractor)
      : BaseJapaneseAnalyzer<LatticeT>(japanese_lattice_populator_resources),
        JapaneseAnalyzerWithLinearAccentScorer<LatticeT>(
            {}, japanese_accent_feature_extractor) {}

  // Pre-allocates all the accent labels and feature vectors.
  absl::Status AllocateAll(LatticeT* lattice,
                           const std::vector<NodeT*>& nodes) const {
    const AccentSystem accent_system =
        this->accent_feature_extractor_ != nullptr
            ? this->accent_feature_extractor_->accent_system()
            : AccentSystem::kTokyo;
    JapaneseAccentPhraseBeginRuleIterator begin_required_iterator;
    for (auto* node : nodes) {
      for (auto& subnode : node->subnodes) {
        const JapaneseAccentPhraseBeginRule begin_rule =
            begin_required_iterator.Advance(subnode.pron());
        if (!ShouldConsiderPitchAccent(subnode.pron())) continue;
        const std::vector<absl::string_view> moras =
            SplitIntoMoras(subnode.pron());
        if (moras.empty()) continue;
        ABSL_RETURN_IF_ERROR(JapaneseAccentFeatureExtractor::InitFeatureVectors(
            moras, begin_rule, lattice, &subnode, accent_system));
      }
    }
    return absl::OkStatus();
  }

  // Sort feature vectors for better cache locality (for dot product).
  void SortAccentFeatureVectorsForTrain(
      const std::vector<NodeT*>& nodes) const {
    for (auto* node : nodes) {
      for (auto& subnode : node->subnodes) {
        if (auto* al = subnode.accent_label; al != nullptr) {
          if (auto* fvecs = al->mutable_feature_vectors(); fvecs != nullptr) {
            for (auto& fvec : *fvecs) {
              if (!fvec.empty()) {
                absl::c_sort(fvec,
                             [](const subako_nlp::IndexedFloatFeature& a,
                                const subako_nlp::IndexedFloatFeature& b) {
                               return a.index < b.index;
                             });
              }
            }
          }
        }
      }
    }
  }

  // Differences from the base class version:
  // * Applies margin bonus if `apply_margin_bonus` is true.
  absl::Status PredictEachAccent(
      LatticeT* lattice, const std::vector<NodeT*>& nodes,
      AnalyzerDiagnostics* diagnostics) const override {
    return this->PredictEachAccentWithMarkov(
        lattice, nodes,
        /*use_oracle_constraints=*/false, apply_margin_bonus_, margin_bonus_);
  }

  void ConfigureForTrain() { apply_margin_bonus_ = true; }

  void ConfigureForTest() { apply_margin_bonus_ = false; }

  void set_accent_margin_bonus(float v) { margin_bonus_ = v; }
  float accent_margin_bonus() const { return margin_bonus_; }

  void set_accent_feature_extractor(
      const JapaneseAccentFeatureExtractor* feature_extractor) {
    this->owned_accent_feature_extractor_ = std::nullopt;
    this->accent_feature_extractor_ = feature_extractor;
  }

 private:
  float margin_bonus_ = 0.25;
  bool apply_margin_bonus_ = true;
};

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_TRAIN_JAPANESE_ANALYZER_WITH_LINEAR_ACCENT_SCORER_FOR_TRAIN_H_
