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

#ifndef MECARI_JAPANESE_NODE_MECARI_H_
#define MECARI_JAPANESE_NODE_MECARI_H_

#include <cstdint>

#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/base_japanese_node.h"
#include "mecari/pitch_accent/accent_label.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/text_lattice/text_lattice_node.h"
#include "subako_nlp/text_lattice/viterbi_decoder_node_data.h"

namespace mecari {

struct JapaneseSubNodeWithAccentLabel : public BaseJapaneseSubNode,
                                        public JapaneseSubNodeAccentLabelData {
  using BaseJapaneseSubNode::BaseJapaneseSubNode;

  JapaneseSubNodeWithAccentLabel(absl::string_view subnode_pron,
                                 absl::Span<std::uint8_t> subnode_lex_accents,
                                 AccentLabel* subnode_accent_label)
      : BaseJapaneseSubNode(subnode_pron, subnode_lex_accents),
        JapaneseSubNodeAccentLabelData{subnode_accent_label} {}
};

struct JapaneseNodeMecari
    : public BaseJapaneseNode<
          JapaneseSubNodeWithAccentLabel,
          ::subako_nlp::TextLatticeNodeWithPrevConstraints<
              ::subako_nlp::TextLatticeViterbiDecoderNodeData<>>> {
  using BaseType =
      BaseJapaneseNode<JapaneseSubNodeWithAccentLabel,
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
#endif  // MECARI_JAPANESE_NODE_MECARI_H_
