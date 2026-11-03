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

#ifndef MECARI_JAPANESE_NODE_MECARI_PRON_ONLY_H_
#define MECARI_JAPANESE_NODE_MECARI_PRON_ONLY_H_

#include "absl/types/span.h"
#include "mecari/base_japanese_node.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/text_lattice/text_lattice_node.h"
#include "subako_nlp/text_lattice/viterbi_decoder_node_data.h"

namespace mecari {

// Mecari pron-only subnodes can have an oracle pitch accent (populated from
// markup) but do not have a predicted pitch accent.
struct JapaneseSubNodeMecariPronOnly
    : public BaseJapaneseSubNode,
      public JapaneseSubNodeInlineOracleAccentData {
  using BaseJapaneseSubNode::BaseJapaneseSubNode;
};

// A Japanese Mecari node for a linear pron prediction model without a pitch
// accent prediction model.
struct JapaneseNodeMecariPronOnly
    : public BaseJapaneseNode<
          JapaneseSubNodeMecariPronOnly,
          ::subako_nlp::TextLatticeNodeWithPrevConstraints<
              ::subako_nlp::TextLatticeViterbiDecoderNodeData<>>> {
  using BaseType =
      BaseJapaneseNode<JapaneseSubNodeMecariPronOnly,
                       ::subako_nlp::TextLatticeNodeWithPrevConstraints<
                           ::subako_nlp::TextLatticeViterbiDecoderNodeData<>>>;
  using BaseType::BaseType;
  using typename BaseType::value_type;

  // Linear node scorer data:
  float score = 0;
  absl::Span<subako_nlp::IndexedFloatFeature> feature_vector;

  void Clear() {
    BaseType::Clear();
    score = 0;
    feature_vector = {};
  }
};

}  // namespace mecari

#endif  // MECARI_JAPANESE_NODE_MECARI_PRON_ONLY_H_
