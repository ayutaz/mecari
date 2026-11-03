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

#ifndef MECARI_JAPANESE_NODE_POPULATOR_ONLY_H_
#define MECARI_JAPANESE_NODE_POPULATOR_ONLY_H_

#include "mecari/base_japanese_node.h"
#include "subako_nlp/text_lattice/text_lattice_node.h"
#include "subako_nlp/text_lattice/viterbi_decoder_node_data.h"

namespace mecari {

// Mecab subnodes can have an oracle pitch accent (populated from markup)
// but do not have a predicted pitch accent.
struct JapaneseSubNodePopulatorOnly
    : public BaseJapaneseSubNode,
      public JapaneseSubNodeInlineOracleAccentData {
  using BaseJapaneseSubNode::BaseJapaneseSubNode;
};

// Populator-only nodes do not have scores but have an `reachable` bool instead
// to check traversibility.
struct JapaneseNodePopulatorOnly
    : public BaseJapaneseNode<
          JapaneseSubNodePopulatorOnly,
          ::subako_nlp::TextLatticeNodeWithPrevConstraints<
              ::subako_nlp::TextLatticeViterbiDecoderNodeData<>>> {
  using BaseType =
      BaseJapaneseNode<JapaneseSubNodePopulatorOnly,
                       ::subako_nlp::TextLatticeNodeWithPrevConstraints<
                           ::subako_nlp::TextLatticeViterbiDecoderNodeData<>>>;
  using BaseType::BaseType;
  using typename BaseType::value_type;

  void Clear() { BaseType::Clear(); }
};

}  // namespace mecari

#endif  // MECARI_JAPANESE_NODE_POPULATOR_ONLY_H_
