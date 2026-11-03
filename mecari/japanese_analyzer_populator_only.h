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

#ifndef MECARI_JAPANESE_ANALYZER_POPULATOR_ONLY_H_
#define MECARI_JAPANESE_ANALYZER_POPULATOR_ONLY_H_

#include "mecari/base_japanese_analyzer.h"
#include "mecari/japanese_lattice_populator_only.h"
#include "subako_nlp/text_lattice/viterbi_decoder.h"

namespace mecari {

template <typename LatticeT = JapaneseLatticePopulatorOnly>
class JapaneseAnalyzerPopulatorOnly : public BaseJapaneseAnalyzer<LatticeT> {
 public:
  using typename BaseJapaneseAnalyzer<LatticeT>::lattice_type;
  using typename BaseJapaneseAnalyzer<LatticeT>::NodeT;

  using BaseJapaneseAnalyzer<LatticeT>::BaseJapaneseAnalyzer;

  JapaneseAnalyzerPopulatorOnly(JapaneseAnalyzerPopulatorOnly&& other) noexcept
      : BaseJapaneseAnalyzer<LatticeT>(std::move(other)) {}

  ~JapaneseAnalyzerPopulatorOnly() override = default;

  // Finds a path through the lattice or returns an empty vector.
  // Prefers longer nodes.
  std::vector<NodeT*> FindBestPath(const LatticeT& lattice) const override {
    return decoder_.Decode(lattice);
  }

 private:
  ::subako_nlp::TextLatticeViterbiDecoder<LatticeT> decoder_ =
      ::subako_nlp::TextLatticeViterbiDecoder<LatticeT>(
          [](const NodeT&, const NodeT&) { return -1; });
};

}  // namespace mecari

#endif  // MECARI_JAPANESE_ANALYZER_POPULATOR_ONLY_H_
