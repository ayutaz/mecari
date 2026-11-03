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

#include "mecari/corpus/merge_consecutive_literal_tokens.h"

#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/strings/match.h"
#include "mecari/corpus.pb.h"
#include "mecari/proto_util.h"

namespace mecari {
namespace {
bool HasParalingusticPron(const Token& token) {
  return token.pron_parts_size() == 1 &&
         absl::StartsWith(token.pron_parts(0).pron(), "<");
}
}  // namespace

absl::Status MergeConsecutiveLiteralTokens(AnnotatedSentence* sentence) {
  int first = -1;
  std::vector<std::pair<int, int>> ranges_to_delete;
  for (int i = 0; i < sentence->tokens_size(); ++i) {
    if (sentence->tokens(i).token_type() == Token::LITERAL &&
        !HasParalingusticPron(sentence->tokens(i))) {
      if (first == -1) first = i;
    } else if (first != -1) {
      if (first + 1 != i) ranges_to_delete.emplace_back(first + 1, i);
      first = -1;
    }
  }
  if (first != -1 && first + 1 != sentence->tokens_size())
    ranges_to_delete.emplace_back(first + 1, sentence->tokens_size());
  for (const auto& [begin, end] : ranges_to_delete) {
    auto& first_token = *sentence->mutable_tokens(begin - 1);
    first_token.mutable_pron_parts()->Clear();
    first_token.add_pron_parts()->set_pron("*");
    for (int i = begin; i < end; ++i) {
      const Token& token = sentence->tokens(i);
      if (token.has_preceding_space()) *first_token.mutable_surface() += ' ';
      first_token.mutable_surface()->append(token.surface());
    }
  }
  mecari::RemoveSubranges(sentence->mutable_tokens(), ranges_to_delete);
  return absl::OkStatus();
}

}  // namespace mecari
