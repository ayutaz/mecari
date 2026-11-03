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

#include "mecari/fuzzy_pron/fuzzy_token_to_node_aligner.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/check.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/corpus.pb.h"
#include "mecari/japanese_moras.h"

namespace mecari::fuzzy_token_to_node_aligner_internal {

std::vector<std::string> GetTokenMoras(const Token& token, int token_part_index,
                                       int token_pron_begin, std::size_t len) {
  std::vector<std::string> result;
  std::size_t consumed = 0;
  while (consumed < len && token_part_index < token.pron_parts_size()) {
    const auto& part = token.pron_parts(token_part_index);
    const absl::string_view part_pron = part.pron();
    const std::size_t next_len =
        std::min(len - consumed, part_pron.size() - token_pron_begin);
    AppendAsMoras(part_pron.substr(token_pron_begin, next_len), true, &result);
    consumed += next_len;
    ++token_part_index;
    token_pron_begin = 0;
  }
  return result;
}

MoraAlignment GetMoraAlignment(
    absl::Span<const std::string> first_moras,
    absl::Span<const std::string> second_moras,
    absl::Span<const std::pair<std::size_t, std::size_t>>
        fuzzy_match_alignment) {
  MoraAlignment result;
  std::size_t first_mora_index = 0, first_consumed = 0;
  std::size_t second_mora_index = 0, second_consumed = 0;
  const std::pair<std::size_t, std::size_t>* prev = nullptr;
  for (const auto& fuzzy_pair : fuzzy_match_alignment) {
    if (prev != nullptr) {
      // Append 1 mora to previous result if we overran on one of the sequences.
      const bool second_overran =
          second_consumed > prev->second && first_consumed < fuzzy_pair.first;
      const bool first_overran =
          first_consumed > prev->first && second_consumed < fuzzy_pair.second;
      if (first_overran != second_overran) {
        if (second_overran) {
          DCHECK_LT(first_mora_index, first_moras.size())
              << "first_consumed=" << first_consumed
              << " fuzzy_pair.first=" << fuzzy_pair.first;
          first_consumed += first_moras[first_mora_index].size();
          result.back().first.push_back(first_moras[first_mora_index++]);
        }
        if (first_overran) {
          DCHECK_LT(second_mora_index, second_moras.size())
              << "second_consumed=" << second_consumed
              << " fuzzy_pair.second=" << fuzzy_pair.second;
          second_consumed += second_moras[second_mora_index].size();
          result.back().second.push_back(second_moras[second_mora_index++]);
        }
      }
    }
    while (first_consumed < fuzzy_pair.first &&
           second_consumed < fuzzy_pair.second) {
      DCHECK_LT(first_mora_index, first_moras.size())
          << "first_consumed=" << first_consumed
          << " fuzzy_pair.first=" << fuzzy_pair.first;
      DCHECK_LT(second_mora_index, second_moras.size())
          << "second_consumed=" << second_consumed
          << " fuzzy_pair.second=" << fuzzy_pair.second;
      first_consumed += first_moras[first_mora_index].size();
      second_consumed += second_moras[second_mora_index].size();
      result.push_back({{first_moras[first_mora_index++]},
                        {second_moras[second_mora_index++]}});
    }
    // Append moras that underrun to previous result.
    while (first_consumed < fuzzy_pair.first) {
      DCHECK_LT(first_mora_index, first_moras.size())
          << "first_consumed=" << first_consumed
          << " fuzzy_pair.first=" << fuzzy_pair.first;
      first_consumed += first_moras[first_mora_index].size();
      result.back().first.push_back(first_moras[first_mora_index++]);
    }
    while (second_consumed < fuzzy_pair.second) {
      DCHECK_LT(second_mora_index, second_moras.size())
          << "second_consumed=" << second_consumed
          << " fuzzy_pair.second=" << fuzzy_pair.second;
      second_consumed += second_moras[second_mora_index].size();
      result.back().second.push_back(second_moras[second_mora_index++]);
    }
    prev = &fuzzy_pair;
  }
  return result;
}

}  // namespace mecari::fuzzy_token_to_node_aligner_internal
