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

#include "mecari/mecab_mozc/transition_matrix.h"

#include "absl/status/status.h"
#include "mecari/mecab_mozc/transition_matrix.lite.fbs.h"

namespace mecari {

TransitionMatrix::TransitionMatrix(const TransitionMatrixData* data)
    : data_(data),
      lsize_(data_->left_size()),
      rsize_(data_->right_size()),
      matrix_(data->matrix()) {
  if (!IsValidData(data))
    status_ = absl::InvalidArgumentError("matrix data is empty.");
}

TransitionMatrix::~TransitionMatrix() = default;

// static
bool TransitionMatrix::IsValidData(const TransitionMatrixData* data) {
  return data->matrix() != nullptr && data->matrix()->size() > 16;
}

}  // namespace mecari
