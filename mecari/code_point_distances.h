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

#ifndef MECARI_CODE_POINT_DISTANCES_H_
#define MECARI_CODE_POINT_DISTANCES_H_

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>

#include "gloop/util/gtl/unique_array.h"
#include "mecari/text.h"

namespace mecari {

// Distances from each code point in the input text to closest
// preceding and following code point matching the given predicate.
//
// The distance is inclusive, i.e. it is 0 if the code point itself matches
// the predicate.
class CodePointDistances {
 public:
  template <typename PredicateFn>
  static CodePointDistances Find(const Text& text, PredicateFn&& predicate);

  // Distance from the i-th code point to the closest matching preceding
  // code point. Inclusive: returns 0 if the code point itself matches.
  //
  // Requires: 0 <= i <= text.size()
  std::optional<std::uint32_t> preceding_distance(std::size_t i) const {
    const auto result = distances_[i].left;
    if (result == kNone) return std::nullopt;
    return result;
  }

  // Distance from the i-th code point to the closest matching following
  // code point. Inclusive: returns 0 if the code point itself matches.
  //
  // Requires: 0 <= i <= text.size()
  std::optional<std::uint32_t> following_distance(std::size_t i) const {
    const auto result = distances_[i].right;
    if (result == kNone) return std::nullopt;
    return result;
  }

 private:
  static constexpr std::uint32_t kNone =
      std::numeric_limits<std::uint32_t>::max();

  struct BiDistance {
    std::uint32_t left;
    std::uint32_t right;
  };

  gtl::UniqueArray<BiDistance> distances_;
};

template <typename PredicateFn>
CodePointDistances CodePointDistances::Find(const Text& text,
                                            PredicateFn&& predicate) {
  CodePointDistances result;
  const std::size_t n = text.size();
  if (n == 0) return result;
  result.distances_ = gtl::MakeUniqueArrayForOverwrite<BiDistance>(n + 1);
  auto* dist = result.distances_.data();

  // Find the first match.
  constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();
  std::uint32_t first_match_i = kNone;
  for (std::size_t i = 0; i < n; ++i) {
    if (predicate(i)) {
      first_match_i = i;
      break;
    }
  }
  if (first_match_i == kNone) {
    for (std::size_t i = 0; i <= n; ++i) dist[i].left = dist[i].right = kNone;
    return result;
  }

  // Populate distances to the first match.
  for (std::size_t i = 0; i < first_match_i; ++i) {
    dist[i].left = kNone;
    dist[i].right = first_match_i - i;
  }
  dist[first_match_i].left = dist[first_match_i].right = 0;

  // Populate left distances.
  std::uint32_t match_pos = first_match_i;
  for (std::size_t i = first_match_i + 1; i < n; ++i) {
    if (predicate(i)) match_pos = i;
    dist[i].left = i - match_pos;
  }
  dist[n].left = n - match_pos;

  // Populate right distances.

  // `match_pos` is now the index of the last match.
  for (std::size_t i = n + 1; i-- > match_pos;) dist[i].right = kNone;
  dist[match_pos].right = 0;

  for (std::size_t i = match_pos; i-- > 0;) {
    if (predicate(i)) match_pos = i;
    dist[i].right = match_pos - i;
  }
  return result;
}

}  // namespace mecari

#endif  // MECARI_CODE_POINT_DISTANCES_H_
