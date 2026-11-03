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

#ifndef MECARI_JAPANESE_LATTICE_MECARI_PRON_ONLY_H_
#define MECARI_JAPANESE_LATTICE_MECARI_PRON_ONLY_H_

#include "mecari/base_japanese_lattice.h"
#include "mecari/base_japanese_lattice_mecari.h"
#include "mecari/japanese_node_mecari_pron_only.h"
#include "subako_nlp/mallocator/mallocator.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/text_lattice/text_lattice.h"

namespace mecari {

using JapaneseLatticeMecariPronOnlyAllocator = ::subako_nlp::MAllocator<
    BaseJapaneseLatticeAllocator<JapaneseNodeMecariPronOnly>,
    ::subako_nlp::mallocator::AllocT<subako_nlp::IndexedFloatFeature, 8192>>;

// A lattice for a linear Mecari path prediction model without a pitch accent
// prediction model.
class JapaneseLatticeMecariPronOnly
    : public BaseJapaneseLatticeMecari<JapaneseLatticeMecariPronOnly,
                                       JapaneseNodeMecariPronOnly,
                                       JapaneseLatticeMecariPronOnlyAllocator> {
  using Base =
      BaseJapaneseLatticeMecari<JapaneseLatticeMecariPronOnly,
                                JapaneseNodeMecariPronOnly,
                                JapaneseLatticeMecariPronOnlyAllocator>;

 public:
  using typename Base::allocator_type;
  using typename Base::read_only_type;
  using typename Base::value_type;

  using Base::Base;
};

}  // namespace mecari

#endif  // MECARI_JAPANESE_LATTICE_MECARI_PRON_ONLY_H_
