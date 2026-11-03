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

#ifndef MECARI_PROTO_UTIL_H_
#define MECARI_PROTO_UTIL_H_

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "absl/log/check.h"
#include "absl/types/span.h"
#include "google/protobuf/repeated_field.h"
#include "google/protobuf/repeated_ptr_field.h"

namespace mecari {

// Moves all elements from `src` and appends them to `dst`, leaving `src` empty.
template <typename T>
void ExtractAndAppendElements(google::protobuf::RepeatedPtrField<T>* src,
                              google::protobuf::RepeatedPtrField<T>* dst) {
  dst->Reserve(dst->size() + src->size());
  for (T& elem : *src) {
    *dst->Add() = std::move(elem);
  }
  src->Clear();
}

// Removes elements at the indices in `indices` from `field`, preserving the
// relative order of remaining elements. Duplicate or unsorted indices are
// handled safely. Returns the number of removed elements.
template <typename T, typename IndexContainer>
int RemoveAt(google::protobuf::RepeatedPtrField<T>* field,
             const IndexContainer& indices) {
  if (indices.empty()) return 0;
  std::vector<int> sorted(indices.begin(), indices.end());
  std::sort(sorted.begin(), sorted.end());
  sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
  CHECK_GE(sorted.front(), 0);
  CHECK_LT(sorted.back(), field->size());

  std::size_t idx_pos = 0;
  int write_idx = sorted[0];
  for (int read_idx = sorted[0]; read_idx < field->size(); ++read_idx) {
    if (idx_pos < sorted.size() && read_idx == sorted[idx_pos]) {
      ++idx_pos;
    } else {
      field->SwapElements(write_idx, read_idx);
      ++write_idx;
    }
  }
  const int removed = field->size() - write_idx;
  field->DeleteSubrange(write_idx, removed);
  return removed;
}

// Removes elements in half-open index ranges `[begin, end)` in `subranges` from
// `field`, preserving the relative order of remaining elements. Empty,
// overlapping, or unsorted subranges are handled safely. Returns the number of
// removed elements.
template <typename T>
int RemoveSubranges(google::protobuf::RepeatedPtrField<T>* field,
                    absl::Span<const std::pair<int, int>> subranges) {
  if (subranges.empty() || field->empty()) return 0;
  std::vector<bool> to_remove(field->size(), false);
  bool any_removed = false;
  for (const auto& [begin, end] : subranges) {
    if (begin >= end) continue;
    CHECK_GE(begin, 0);
    CHECK_LE(end, field->size());
    for (int i = begin; i < end; ++i) {
      to_remove[i] = true;
      any_removed = true;
    }
  }
  if (!any_removed) return 0;

  int write_idx = 0;
  for (int read_idx = 0; read_idx < field->size(); ++read_idx) {
    if (!to_remove[read_idx]) {
      if (write_idx != read_idx) {
        field->SwapElements(write_idx, read_idx);
      }
      ++write_idx;
    }
  }
  const int removed = field->size() - write_idx;
  field->DeleteSubrange(write_idx, removed);
  return removed;
}

// Sorts `field` in ascending order and removes consecutive duplicates.
template <typename T>
void SortAndUnique(google::protobuf::RepeatedField<T>* field) {
  std::sort(field->begin(), field->end());
  field->erase(std::unique(field->begin(), field->end()), field->end());
}

}  // namespace mecari

#endif  // MECARI_PROTO_UTIL_H_
