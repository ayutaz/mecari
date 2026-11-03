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

#ifndef MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_G2P_TRAIN_LATTICE_H_
#define MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_G2P_TRAIN_LATTICE_H_

#include "mecari/foreign_script/foreign_to_kana/g2p_lattice.h"

namespace mecari::foreign_to_kana {

struct G2PTrainNode : public G2PNode {
  bool disallowed = false;

  void Clear() {
    G2PNode::Clear();
    disallowed = false;
  }
};

class G2PTrainLattice : public BaseG2PLattice<G2PTrainLattice, G2PTrainNode> {
 public:
  using BaseG2PLattice<G2PTrainLattice, G2PTrainNode>::BaseG2PLattice;

  bool IsNodeAllowed(const G2PTrainNode* node) const {
    if (use_disallowed_flag_) {
      return !node->disallowed;
    }
    return BaseG2PLattice<G2PTrainLattice, G2PTrainNode>::IsNodeAllowed(node);
  }

  void set_use_disallowed_flag(bool use) { use_disallowed_flag_ = use; }

 private:
  bool use_disallowed_flag_ = false;
};

}  // namespace mecari::foreign_to_kana

#endif  // MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_G2P_TRAIN_LATTICE_H_
