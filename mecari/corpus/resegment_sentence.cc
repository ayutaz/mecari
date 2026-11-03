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

#include "mecari/corpus/resegment_sentence.h"

#include <string>

#include "absl/algorithm/container.h"
#include "absl/log/check.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "google/protobuf/message.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "mecari/corpus.pb.h"
#include "mecari/corpus_to_ltsv.h"
#include "mecari/detokenizer.h"
#include "mecari/special_prons.h"

namespace mecari {
namespace resegment_sentence_internal {

void ClearAccents(AnnotatedSentence* sentence) {
  for (auto& token : *sentence->mutable_tokens())
    for (auto& pron_part : *token.mutable_pron_parts())
      pron_part.clear_accent();
}

std::string SentenceForSummary(const AnnotatedSentence& sentence) {
  return absl::StrCat(
      Detokenize(sentence), ":",
      absl::StrJoin(sentence.tokens(), " ",
                    [&](std::string* out, const Token& token) {
                      CHECK_OK(ToString(token.pron_parts(), out,
                                        LTSV_OUTPUT_SKIP_LEXICAL_ACCENTS))
                          << "in sentence:\n"
                          << google::protobuf::Utf8Format(sentence);
                    }));
}

std::string MakeSummary(absl::string_view summary_prefix,
                        absl::string_view sentence_summary,
                        absl::string_view error_message) {
  std::string result;
  absl::StrAppend(&result, summary_prefix);
  if (!error_message.empty()) {
    absl::StrAppend(&result, "!", error_message, ":");
  } else if (!result.empty()) {
    result += ':';
  }
  absl::StrAppend(&result, sentence_summary);
  return result;
}

}  // namespace resegment_sentence_internal

void PopulateSentenceForResegmentation(const AnnotatedSentence& input,
                                       AnnotatedSentence* output) {
  output->Clear();
  Token* cur_token = nullptr;
  for (const auto& token : input.tokens()) {
    // Start a new token for the first token or around sil & unk tokens.
    if (cur_token == nullptr || IsSilToken(*cur_token) ||
        IsUnkToken(*cur_token) || IsSilToken(token) || IsUnkToken(token) ||
        !cur_token->semiotic_types().empty() ||
        !token.semiotic_types().empty()) {
      cur_token = output->add_tokens();
      *cur_token = token;
      if (IsSilToken(token) && token.pron_parts(0).pron() != kAnySil) {
        // Exact sil, e.g. sil-s, does not need to be a COMPOUND.
        cur_token->set_token_type(Token::TOKEN);
      } else if (IsUnkToken(*cur_token) ||
                 token.token_type() == Token::LITERAL) {
        cur_token->set_token_type(Token::LITERAL);
      } else if (cur_token->semiotic_types().empty()) {
        cur_token->set_token_type(Token::COMPOUND);
      }
    } else {
      if (token.has_preceding_space()) *cur_token->mutable_surface() += ' ';
      cur_token->mutable_surface()->append(token.surface());
      absl::c_copy(token.pron_parts(),
                   google::protobuf::RepeatedFieldBackInserter(
                       cur_token->mutable_pron_parts()));
    }
  }
}

}  // namespace mecari
