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

#ifndef MECARI_JAPANESE_ANALYZER_LINEAR_H_
#define MECARI_JAPANESE_ANALYZER_LINEAR_H_

#include <string>
#include <utility>

#include "mecari/base_japanese_analyzer.h"
#include "mecari/japanese_analyzer_linear_resources.h"
#include "mecari/japanese_analyzer_with_linear_node_scorer.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/pitch_accent/japanese_analyzer_with_linear_accent_scorer.h"

namespace mecari {

template <typename LatticeT = JapaneseLatticeMecari>
class JapaneseAnalyzerLinear
    : public JapaneseAnalyzerWithLinearNodeScorer<LatticeT>,
      public JapaneseAnalyzerWithLinearAccentScorer<LatticeT> {
 public:
  using typename BaseJapaneseAnalyzer<LatticeT>::lattice_type;

  explicit JapaneseAnalyzerLinear(
      OwnedJapaneseAnalyzerLinearResources owned_resources)
      : BaseJapaneseAnalyzer<LatticeT>(
            std::move(owned_resources.lattice_populator_resources)),
        JapaneseAnalyzerWithLinearNodeScorer<LatticeT>(
            {}, std::move(owned_resources.feature_extractor)),
        JapaneseAnalyzerWithLinearAccentScorer<LatticeT>(
            {}, std::move(owned_resources.accent_feature_extractor)),
        owned_resources_(std::move(owned_resources)) {}

  // Optional backing buffer (public to simplify demo code).
  const char* owned_buffer() const {
    const std::string* str = owned_resources_.data_buf.get();
    if (str == nullptr) return nullptr;
    return str->data();
  }

 private:
  OwnedJapaneseAnalyzerLinearResources owned_resources_;
};

}  // namespace mecari

#endif  // MECARI_JAPANESE_ANALYZER_LINEAR_H_
