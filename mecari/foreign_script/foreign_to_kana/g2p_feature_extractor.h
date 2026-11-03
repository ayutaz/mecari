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

#ifndef MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_G2P_FEATURE_EXTRACTOR_H_
#define MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_G2P_FEATURE_EXTRACTOR_H_

#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/foreign_script/foreign_to_kana/g2p_lattice.h"
#include "subako_nlp/structured_perceptron/feature_indexer.h"
#include "subako_nlp/text_lattice/text_lattice.h"

namespace mecari::foreign_to_kana {

// Populates G2PNode::feature_vector for each node in the lattice.
//
// Features are keyed by string tags and hashed via the feature indexer's
// fingerprint function at training time (MutableFeatureIndexer) or at
// inference time (FeatureIndexer). The extractor itself is stateless.
class G2PFeatureExtractor {
 public:
  G2PFeatureExtractor() = default;

  // Populates node->feature_vector for all non-BOS/EOS nodes in `lattice`.
  // `grapheme_clusters` is the list of grapheme cluster strings that make up
  // the source word (same ordering as the lattice positions).
  //
  // Uses `feature_indexer` to map feature keys → feature indices.
  // Works with both MutableFeatureIndexer (training) and FeatureIndexer
  // (inference) via the BaseFeatureIndexer interface.
  void PopulateFeatures(absl::Span<const absl::string_view> grapheme_clusters,
                        const subako_nlp::BaseFeatureIndexer& feature_indexer,
                        subako_nlp::ReadOnlyTextLattice<G2PNode>* lattice,
                        bool debug = false,
                        bool include_all_in_debug = false) const;
};

}  // namespace mecari::foreign_to_kana

#endif  // MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_G2P_FEATURE_EXTRACTOR_H_
