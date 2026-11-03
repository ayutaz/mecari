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

#ifndef MECARI_FUZZY_PRON_JAPANESE_FUZZY_PRON_MATCH_H_
#define MECARI_FUZZY_PRON_JAPANESE_FUZZY_PRON_MATCH_H_

#include <cstddef>
#include <utility>
#include <vector>

#include "absl/strings/string_view.h"

namespace mecari {

// Pron/Reading insensitive string match.
// Returns the matching score. No matching returns zero.
// `alignments` stores byte level alignments.
using MatchedAlignments = std::vector<std::pair<std::size_t, std::size_t>>;

// Returns a match score. Higher score means a better match.
// When there is no match, the score is 0.
int FuzzyPronMatch(absl::string_view pron1, absl::string_view pron2,
                   MatchedAlignments* alignments = nullptr);

// Pron/Reading insensitive string equality.
inline bool FuzzyPronEq(absl::string_view a, absl::string_view b) {
  return FuzzyPronMatch(a, b) != 0;
}

// Pron/Reading insensitive string match.
// `consumed` stores the consumed byte length in `text`.
//
// Returns the match score, or 0 when there is no match.
int FuzzyPronStartsWith(absl::string_view text, absl::string_view prefix,
                        int* consumed = nullptr,
                        MatchedAlignments* alignments = nullptr);

inline bool IsFuzzyPronPrefix(absl::string_view text,
                              absl::string_view prefix) {
  return FuzzyPronStartsWith(text, prefix) > 0;
}

}  // namespace mecari

#endif  // MECARI_FUZZY_PRON_JAPANESE_FUZZY_PRON_MATCH_H_
