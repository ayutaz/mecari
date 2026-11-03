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

#ifndef MECARI_MECAB_MOZC_JAPANESE_LATTICE_MECAB_H_
#define MECARI_MECAB_MOZC_JAPANESE_LATTICE_MECAB_H_

#include "mecari/base_japanese_lattice.h"
#include "mecari/mecab_mozc/japanese_node_mecab.h"

namespace mecari {

using JapaneseLatticeMecabAllocator =
    BaseJapaneseLatticeAllocator<JapaneseNodeMecab>;

class JapaneseLatticeMecab
    : public BaseJapaneseLattice<JapaneseLatticeMecab, JapaneseNodeMecab,
                                 JapaneseLatticeMecabAllocator> {
  using Base = BaseJapaneseLattice<JapaneseLatticeMecab, JapaneseNodeMecab,
                                   JapaneseLatticeMecabAllocator>;

 public:
  using typename Base::allocator_type;
  using typename Base::read_only_type;
  using typename Base::value_type;

  using Base::Base;
};

}  // namespace mecari

#endif  // MECARI_MECAB_MOZC_JAPANESE_LATTICE_MECAB_H_
