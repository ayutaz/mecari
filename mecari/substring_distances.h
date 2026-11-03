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

#include <optional>
#ifndef MECARI_SUBSTRING_DISTANCES_H_
#define MECARI_SUBSTRING_DISTANCES_H_

#include <cstdint>
#include <vector>

#include "absl/strings/string_view.h"
#include "marisa/trie.h"
#include "mecari/text.h"

namespace mecari {

// A data structure that, given a set of substrings and a string,
// can efficiently calculate for any given substring from the set
// and a code point index in the text, the distance from that index to the
// closest preceding and/or following substring.
struct SubstringDistances {
  // Complexity: O(|text|) * O(log(|trie|))
  static SubstringDistances Find(const marisa::Trie* trie, const Text& text);

  struct Substring {
    // Substring identity.
    // NB: Does not point to the original string.
    absl::string_view str;

    // Code point start indices of this substring in the string.
    std::vector<std::uint32_t> indices;

    // Distance from the given index to the start of the closest
    // preceding substring.
    //
    // Returns 0 if the closest preceding substring starts at the given index.
    //
    // Complexity: O(log(|text|))
    std::optional<std::int32_t> preceding_distance(
        std::uint32_t cp_index) const;

    // Distance from the given index to the start of the closest
    // following substring.
    //
    // Returns 0 if the closest preceding substring starts at the given index.
    //
    // Complexity: O(log(|text|))
    std::optional<std::int32_t> following_distance(
        std::uint32_t cp_index) const;

    // Signed distance from the given index to the start of the closest
    // substring.
    //
    // Complexity: O(log(|text|))
    std::int32_t signed_distance(std::uint32_t cp_index) const;
  };

  std::vector<Substring> substrings;
};

}  // namespace mecari

#endif  // MECARI_SUBSTRING_DISTANCES_H_
