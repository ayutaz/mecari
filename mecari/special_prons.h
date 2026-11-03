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

#ifndef MECARI_SPECIAL_PRONS_H_
#define MECARI_SPECIAL_PRONS_H_

#include "absl/strings/match.h"
#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"

namespace mecari {

// A special Token pron indicating any silence (requires token_type: COMPOUND).
// This is also a prefix for specific silences: "sil-s", "sil-m", "sil-l".
constexpr absl::string_view kAnySil = "sil";

// Empty pronunciation (nothing should be produced, not even a pause).
constexpr absl::string_view kEmptyPron = "∅";

// This indicates any pronunciation when given as a constraint,
// and an unknown pronunciation when produced as a result.
constexpr absl::string_view kUnkPron = "*";

// Whether this is a special prons: ∅, sil-*, or *.
inline bool IsSpecialPron(absl::string_view pron) {
  return pron == mecari::kEmptyPron || pron == mecari::kUnkPron ||
         absl::StartsWith(pron, mecari::kAnySil);
}

inline bool IsUnkToken(const Token& token) {
  return token.pron_parts_size() == 1 && token.pron_parts(0).pron() == kUnkPron;
}

inline bool IsEmptyPronToken(const Token& token) {
  return token.pron_parts_size() == 1 &&
         token.pron_parts(0).pron() == kEmptyPron;
}

inline bool IsSilToken(const Token& token) {
  return token.pron_parts_size() == 1 &&
         absl::StartsWith(token.pron_parts(0).pron(), kAnySil);
}

// Returns true if `str` is a generic any-sil marker ("sil" or "sil" followed
// by a non-'-' character). This distinguishes generic sil from specific
// silences like "sil-m" or "sil-l".
inline bool IsAnySilPrefix(absl::string_view str) {
  return absl::StartsWith(str, kAnySil) &&
         (str.size() == kAnySil.size() || str[kAnySil.size()] != '-');
}

template <typename NodeT>
inline bool IsSilNode(const NodeT* node) {
  return node->subnodes.size() == 1 &&
         absl::StartsWith(node->subnodes[0].pron(), kAnySil);
}

}  // namespace mecari

#endif  // MECARI_SPECIAL_PRONS_H_
