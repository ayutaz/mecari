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

#include "mecari/pitch_accent/accent_label.h"

#include <cstdint>
#include <vector>

#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.h"

namespace mecari {

void AccentLabel::PopulatePredictedAccent(
    const subako_nlp::BaseFeatureIndexer& fi) {
  score_ = 0.0;
  predicted_index_ = 0;
  for (int i = 0; i < feature_vectors_.size(); ++i) {
    if (!is_allowed(i)) continue;  // Not an allowed label
    const float s = fi.Dot(feature_vectors_[i]);
    if (predicted_index_ == 0 || s > score_) {
      predicted_index_ = static_cast<std::uint8_t>(i + 1);
      score_ = s;
    }

    // Record individual feature scores when in debug mode.
    if (debug_ != nullptr && !debug_->debug_feature_vectors.empty() &&
        i < debug_->debug_feature_vectors.size()) {
      for (subako_nlp::DebugFeature& df : debug_->debug_feature_vectors[i]) {
        df.score = fi.Score(df.index, df.value);
      }
    }
  }
}

void AccentLabel::PopulatePredictedAccentWithMarginBonus(
    const subako_nlp::BaseFeatureIndexer& fi, float margin_bonus) {
  score_ = 0.0;
  predicted_index_ = 0;
  for (int i = 0; i < feature_vectors_.size(); ++i) {
    if (!is_allowed(i)) continue;  // Not an allowed label
    float s = fi.Dot(feature_vectors_[i]);
    if (has_oracle_accent() && (i != oracle_index_ - 1)) s += margin_bonus;
    if (predicted_index_ == 0 || s > score_) {
      predicted_index_ = static_cast<std::uint8_t>(i + 1);
      score_ = s;
    }
  }
}

void SubNodeLinearAccentLabelDebug::PopulateDebugFeatureScores(
    const subako_nlp::BaseFeatureIndexer& fi) {
  for (std::vector<subako_nlp::DebugFeature>& dfvec : debug_feature_vectors) {
    for (subako_nlp::DebugFeature& df : dfvec) {
      df.score = fi.Score(df.index, df.value);
    }
  }
}

void AccentLabel::PopulateDebugFeatureScores(
    const subako_nlp::BaseFeatureIndexer& fi) {
  if (debug_ != nullptr) {
    debug_->PopulateDebugFeatureScores(fi);
  }
}

}  // namespace mecari
