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

#ifndef MECARI_BASE_JAPANESE_LATTICE_MECARI_H_
#define MECARI_BASE_JAPANESE_LATTICE_MECARI_H_

#include <memory>

#include "absl/container/flat_hash_map.h"
#include "mecari/base_japanese_lattice.h"
#include "subako_nlp/structured_perceptron/feature.h"

namespace mecari {

// Base class for Mecari Japanese lattices with linear node scorer support.
// Manages optional debug feature vectors on the lattice to avoid storing
// debug pointers in every lattice node.
template <typename SelfT, typename NodeT, typename AllocatorT>
  requires BaseJapaneseNodeConcept<NodeT>
class BaseJapaneseLatticeMecari
    : public BaseJapaneseLattice<SelfT, NodeT, AllocatorT> {
 public:
  using Base = BaseJapaneseLattice<SelfT, NodeT, AllocatorT>;
  using typename Base::allocator_type;
  using typename Base::read_only_type;
  using typename Base::value_type;

  using Base::Base;

  BaseJapaneseLatticeMecari(const BaseJapaneseLatticeMecari&) = delete;
  BaseJapaneseLatticeMecari& operator=(const BaseJapaneseLatticeMecari&) =
      delete;
  BaseJapaneseLatticeMecari(BaseJapaneseLatticeMecari&&) noexcept = default;
  BaseJapaneseLatticeMecari& operator=(BaseJapaneseLatticeMecari&&) noexcept =
      default;

  const subako_nlp::DebugFeatureVector* debug_feature_vector(
      const NodeT* node) const {
    if (debug_feature_vectors_ == nullptr) return nullptr;
    auto it = debug_feature_vectors_->find(node);
    return it != debug_feature_vectors_->end() ? &it->second : nullptr;
  }

  subako_nlp::DebugFeatureVector* find_debug_feature_vector(const NodeT* node) {
    if (debug_feature_vectors_ == nullptr) return nullptr;
    auto it = debug_feature_vectors_->find(node);
    return it != debug_feature_vectors_->end() ? &it->second : nullptr;
  }

  subako_nlp::DebugFeatureVector* mutable_debug_feature_vector(
      const NodeT* node) {
    if (debug_feature_vectors_ == nullptr) {
      debug_feature_vectors_ = std::make_unique<
          absl::flat_hash_map<const NodeT*, subako_nlp::DebugFeatureVector>>();
    }
    return &(*debug_feature_vectors_)[node];
  }

  void ClearData() {
    Base::ClearData();
    if (debug_feature_vectors_ != nullptr) {
      debug_feature_vectors_->clear();
    }
  }

 private:
  // A flat hash map is 16 bytes, we save 8 bytes per lattice with a unique_ptr
  // indirection when debugging is disabled.
  std::unique_ptr<
      absl::flat_hash_map<const NodeT*, subako_nlp::DebugFeatureVector>>
      debug_feature_vectors_;
};

}  // namespace mecari

#endif  // MECARI_BASE_JAPANESE_LATTICE_MECARI_H_
