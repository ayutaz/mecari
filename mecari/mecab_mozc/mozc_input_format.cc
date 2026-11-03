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

#include "mecari/mecab_mozc/mozc_input_format.h"

#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/match.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "gloop/util/status/ret_check.h"
#include "mecari/corpus.pb.h"
#include "mecari/pitch_accent/japanese_pitch_accent_annotation_parser.h"
#include "re2/re2.h"

namespace mecari {

absl::Status ParseMozcInputFormat(absl::string_view text,
                                  AnnotatedSentence* corpus) {
  RET_CHECK(corpus);
  corpus->Clear();

  const std::vector<absl::string_view> fields = absl::StrSplit(text, '|');
  static LazyRE2 kForcePronRe = {"^([^{]*){([^:}]+):([^}]*)}(.*)$"};

  bool next_has_preceding_space = false;
  auto add_token = [&corpus, &next_has_preceding_space](
                       absl::string_view surface,
                       absl::string_view pron) -> absl::Status {
    auto normalized = absl::StripAsciiWhitespace(surface);
    if (!normalized.empty()) {
      auto* token = corpus->add_tokens();
      if (absl::StartsWith(surface, "*")) {
        surface.remove_prefix(1);
        token->set_token_type(Token::TOKEN);
      } else if (absl::StartsWith(surface, "@")) {
        surface.remove_prefix(1);
        token->set_token_type(Token::LITERAL);
      } else {
        token->set_token_type(Token::COMPOUND);
      }
      token->set_surface(surface);
      if (absl::StrContains(pron, '_')) {
        ABSL_RETURN_IF_ERROR(
            ParsePronWithLexicalAccents(pron, token->mutable_pron_parts()));
      } else {
        ABSL_RETURN_IF_ERROR(
            ParsePronWithInlineAccents(pron, token->mutable_pron_parts()));
      }
      token->set_has_preceding_space(next_has_preceding_space);
    }
    next_has_preceding_space = !surface.empty() && normalized.empty();
    return absl::OkStatus();
  };

  std::string pre, surface, pron, tail;
  for (absl::string_view field : fields) {
    while (
        RE2::PartialMatch(field, *kForcePronRe, &pre, &surface, &pron, &tail)) {
      ABSL_RETURN_IF_ERROR(add_token(pre, ""));
      ABSL_RETURN_IF_ERROR(add_token(surface, pron));
      field = tail;
    }
    ABSL_RETURN_IF_ERROR(add_token(field, ""));
  }

  for (int i = 0; i < corpus->tokens_size(); ++i) {
    auto* token = corpus->mutable_tokens(i);
    if (i == 0) token->set_has_preceding_space(false);
    if (absl::StartsWith(token->surface(), " ")) {
      absl::StripLeadingAsciiWhitespace(token->mutable_surface());
      if (i > 0) token->set_has_preceding_space(true);
    }
    if (absl::EndsWith(token->surface(), " ")) {
      absl::StripTrailingAsciiWhitespace(token->mutable_surface());
      if (i + 1 < corpus->tokens_size())
        corpus->mutable_tokens(i + 1)->set_has_preceding_space(true);
    }

    RET_CHECK(!token->surface().empty());
  }

  return absl::OkStatus();
}

absl::StatusOr<AnnotatedSentence> ParseMozcInputFormat(absl::string_view text) {
  AnnotatedSentence sentence;
  ABSL_RETURN_IF_ERROR(ParseMozcInputFormat(text, &sentence));
  return sentence;
}

}  // namespace mecari
