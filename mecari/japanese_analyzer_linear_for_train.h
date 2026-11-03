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

#ifndef MECARI_JAPANESE_ANALYZER_LINEAR_FOR_TRAIN_H_
#define MECARI_JAPANESE_ANALYZER_LINEAR_FOR_TRAIN_H_

#include "mecari/base_japanese_analyzer.h"
#include "mecari/japanese_analyzer_with_linear_node_scorer_for_train.h"
#include "mecari/japanese_feature_extractor.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_lattice_populator_resources.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.h"
#include "mecari/pitch_accent/train/japanese_analyzer_with_linear_accent_scorer_for_train.h"

namespace mecari {

template <typename LatticeT = JapaneseLatticeMecari,
          typename FeatureExtractor = JapaneseFeatureExtractor>
class JapaneseAnalyzerLinearForTrain
    : public JapaneseAnalyzerWithLinearNodeScorerForTrain<LatticeT,
                                                          FeatureExtractor>,
      public JapaneseAnalyzerWithLinearAccentScorerForTrain<LatticeT> {
 public:
  explicit JapaneseAnalyzerLinearForTrain(
      JapaneseLatticePopulatorResources lattice_populator_resources,
      const FeatureExtractor* feature_extractor,
      const JapaneseAccentFeatureExtractor* accent_feature_extractor)
      : BaseJapaneseAnalyzer<LatticeT>(lattice_populator_resources),
        JapaneseAnalyzerWithLinearNodeScorerForTrain<LatticeT,
                                                     FeatureExtractor>(
            {}, feature_extractor),
        JapaneseAnalyzerWithLinearAccentScorerForTrain<LatticeT>(
            {}, accent_feature_extractor) {}
};

}  // namespace mecari

#endif  // MECARI_JAPANESE_ANALYZER_LINEAR_FOR_TRAIN_H_
