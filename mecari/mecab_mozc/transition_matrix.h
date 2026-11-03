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

#ifndef MECARI_MECAB_MOZC_TRANSITION_MATRIX_H_
#define MECARI_MECAB_MOZC_TRANSITION_MATRIX_H_

#include <cstddef>
#include <cstdint>

#include "absl/log/check.h"
#include "absl/status/status.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/vector.h"
#include "gloop/util/status/status.h"
#include "mecari/corpus.pb.h"
#include "mecari/mecab_mozc/transition_matrix.lite.fbs.h"

namespace mecari {

// TransitionMatrix is a class to store the
// HMM (class LM) transition table used in Mozc or MeCab.
// This class is used to emulate the Mozc/MeCab tokenization
// with mecari.
class TransitionMatrix {
 public:
  explicit TransitionMatrix(const TransitionMatrixData* data);

  TransitionMatrix();
  TransitionMatrix(TransitionMatrix&&) noexcept = default;
  virtual ~TransitionMatrix();

  virtual absl::Status status() const { return status_; }

  static bool IsValidData(const TransitionMatrixData* data);

  template <typename NodeT>
  int GetScore(const NodeT& lnode, const NodeT& rnode) const {
    const std::int_fast16_t score =
        rnode.has_attribute(NodeT::UNK_NODE) ? data_->unk_score() : rnode.score;
    return GetTransitionScore(lnode, rnode) + score;
  }

  template <typename NodeT>
  int GetTransitionScore(const NodeT& lnode, const NodeT& rnode) const {
    const uint32_t rid =
        lnode.has_attribute(NodeT::UNK_NODE) ? data_->unk_rid() : lnode.rid;
    const uint32_t lid =
        rnode.has_attribute(NodeT::UNK_NODE) ? data_->unk_lid() : rnode.lid;
    return GetTransitionScore(lid, rid);
  }

  int GetTransitionScore(uint32_t lid, uint32_t rid) const {
    CHECK_LT(lid, rsize_) << "lsize=" << lsize_;
    CHECK_LT(rid, lsize_) << "rsize=" << rsize_;
    return matrix_->Get(rid + lsize_ * lid);
  }

  int GetTransitionCost(uint32_t lid, uint32_t rid) const {
    return -GetTransitionScore(lid, rid);
  }

  // Returns the cost of a dictionary entry when it is the entire input.
  int32_t GetStandaloneEntryCost(const Token& entry) const {
    // NB: 0 is the lid/rid of BOS and EOS.
    return GetTransitionCost(0, entry.rid()) + entry.cost() +
           GetTransitionCost(entry.lid(), 0);
  }

 private:
  const TransitionMatrixData* data_ = nullptr;
  const std::size_t lsize_ = 0;
  const std::size_t rsize_ = 0;
  const flatbuffers::Vector<std::int16_t>* matrix_ = nullptr;
  absl::Status status_;
};

}  // namespace mecari
#endif  // MECARI_MECAB_MOZC_TRANSITION_MATRIX_H_
