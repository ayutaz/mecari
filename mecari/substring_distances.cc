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

#include "mecari/substring_distances.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "absl/container/flat_hash_map.h"
#include "absl/strings/string_view.h"
#include "marisa/agent.h"
#include "marisa/trie.h"
#include "mecari/text.h"

namespace mecari {

std::optional<std::int32_t> SubstringDistances::Substring::preceding_distance(
    std::uint32_t cp_index) const {
  const auto begin = indices.begin();
  const auto end = indices.end();
  auto upper_bound = std::upper_bound(begin, end, cp_index);
  if (upper_bound == begin) return std::nullopt;
  return cp_index - *--upper_bound;
}

std::optional<std::int32_t> SubstringDistances::Substring::following_distance(
    std::uint32_t cp_index) const {
  const auto begin = indices.begin();
  const auto end = indices.end();
  auto lower_bound = std::lower_bound(begin, end, cp_index);
  if (lower_bound == end) return std::nullopt;
  return *lower_bound - cp_index;
}

std::int32_t SubstringDistances::Substring::signed_distance(
    std::uint32_t cp_index) const {
  const auto begin = indices.begin();
  const auto end = indices.end();
  auto lower_bound = std::lower_bound(begin, end, cp_index);
  if (lower_bound == end) return *--lower_bound - cp_index;
  const std::int32_t right_distance = *lower_bound - cp_index;
  if (right_distance == 0 || lower_bound == begin) return right_distance;
  --lower_bound;
  const std::int32_t left_distance = *lower_bound - cp_index;
  return right_distance < -left_distance ? right_distance : left_distance;
}

SubstringDistances SubstringDistances::Find(const marisa::Trie* trie,
                                            const Text& text) {
  SubstringDistances result;
  if (trie == nullptr) return result;
  absl::flat_hash_map<absl::string_view, std::size_t> tokens;
  marisa::Agent agent;
  for (std::size_t i = 0; i < text.size(); ++i) {
    agent.set_query(text.utf8_slice(i));
    while (trie->common_prefix_search(agent)) {
      const absl::string_view token = agent.key().str();
      std::size_t out_index;
      if (const auto it = tokens.find(token); it != tokens.end()) {
        out_index = it->second;
      } else {
        out_index = result.substrings.size();
        result.substrings.push_back(SubstringDistances::Substring{token});
        tokens.emplace(token, out_index);
      }
      result.substrings[out_index].indices.push_back(i);
    }
  }
  return result;
}

}  // namespace mecari
