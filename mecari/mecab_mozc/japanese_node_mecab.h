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

#ifndef MECARI_MECAB_MOZC_JAPANESE_NODE_MECAB_H_
#define MECARI_MECAB_MOZC_JAPANESE_NODE_MECAB_H_

#include <cstdint>

#include "mecari/base_japanese_node.h"
#include "subako_nlp/text_lattice/text_lattice_node.h"
#include "subako_nlp/text_lattice/viterbi_decoder_node_data.h"

namespace mecari {

// Mecab subnodes can have an oracle pitch accent (populated from markup)
// but do not have a predicted pitch accent.
struct JapaneseSubNodeMecab : public BaseJapaneseSubNode,
                              public JapaneseSubNodeInlineOracleAccentData {
  using BaseJapaneseSubNode::BaseJapaneseSubNode;
};

struct JapaneseNodeMecab
    : public BaseJapaneseNode<
          JapaneseSubNodeMecab,
          ::subako_nlp::TextLatticeNodeWithPrevConstraints<
              ::subako_nlp::TextLatticeViterbiDecoderNodeData<>>> {
  using BaseType =
      BaseJapaneseNode<JapaneseSubNodeMecab,
                       ::subako_nlp::TextLatticeNodeWithPrevConstraints<
                           ::subako_nlp::TextLatticeViterbiDecoderNodeData<>>>;
  using BaseType::BaseType;
  using typename BaseType::value_type;

  std::int16_t score = 0;  // bias score
  std::uint16_t lid = 0;   // left context id
  std::uint16_t rid = 0;   // right context id

  void Clear() {
    BaseType::Clear();
    score = 0;
    lid = rid = 0;
  }
};

}  // namespace mecari

#endif  // MECARI_MECAB_MOZC_JAPANESE_NODE_MECAB_H_
