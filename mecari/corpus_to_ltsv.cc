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

#include "mecari/corpus_to_ltsv.h"

#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "absl/strings/strip.h"
#include "absl/types/span.h"
#include "google/protobuf/message.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "mecari/corpus.pb.h"
#include "mecari/japanese_moras.h"

namespace mecari {

absl::Status ToString(const Token::PronPart& part, std::string* out,
                      int flags) {
  if ((flags & LTSV_OUTPUT_SKIP_ACCENTS) == 0 && part.has_accent()) {
    if (part.accent().begin_group()) {
      *out += '^';
    } else if ((flags & LTSV_OUTPUT_NO_ACCENT_CONTINUATION_MARKERS) == 0) {
      *out += '>';
    }
    if (part.accent().type() != 0) {
      const auto moras = SplitIntoMoras(part.pron());
      if (part.accent().type() > moras.size()) {
        out->append(part.pron());
        return absl::InvalidArgumentError(absl::StrCat(
            "Invalid accent type ", part.accent().type(), " for a pron with ",
            moras.size(), " moras [", absl::StrJoin(moras, " "), "] in [",
            part.pron(), "]"));
      }
      for (const auto mora :
           absl::MakeSpan(moras).subspan(0, part.accent().type()))
        absl::StrAppend(out, mora);
      *out += '!';
      for (const auto mora :
           absl::MakeSpan(moras).subspan(part.accent().type()))
        absl::StrAppend(out, mora);
    } else {
      out->append(part.pron());
    }
  } else {
    out->append(part.pron());
  }
  if ((flags & LTSV_OUTPUT_SKIP_LEXICAL_ACCENTS) == 0 &&
      !part.lex_accent_type().empty()) {
    absl::StrAppend(out, "_", absl::StrJoin(part.lex_accent_type(), ","));
  }
  if ((flags & LTSV_OUTPUT_SPELLING) != 0 && !part.spelling().empty()) {
    absl::StrAppend(out, "/", part.spelling());
  }
  return absl::OkStatus();
}

absl::Status ToString(
    const google::protobuf::RepeatedPtrField<Token::PronPart>& pron_parts,
    std::string* out, int flags) {
  std::vector<std::string> errors;
  out->append(absl::StrJoin(
      pron_parts, " ",
      [flags, &errors](std::string* out, const Token::PronPart& part) {
        const auto status = ToString(part, out, flags);
        if (!status.ok()) errors.push_back(std::string(status.message()));
      }));
  if (!errors.empty())
    return absl::InvalidArgumentError(absl::StrJoin(errors, "\n"));
  return absl::OkStatus();
}

absl::StatusOr<std::string> ToString(
    const google::protobuf::RepeatedPtrField<Token::PronPart>& pron_parts,
    int flags) {
  std::string result;
  ABSL_RETURN_IF_ERROR(ToString(pron_parts, &result, flags));
  return result;
}

absl::StatusOr<std::string> ToLTSV(const Token& token, int flags) {
  std::string result;
  ABSL_RETURN_IF_ERROR(ToLTSV(token, &result, flags));
  return result;
}

absl::Status ToLTSV(const Token& token, std::string* out, int flags) {
  absl::StrAppend(out, "surface:", token.surface());
  if (!token.pron_parts().empty()) {
    out->append("\tpron:");
    ABSL_RETURN_IF_ERROR(ToString(token.pron_parts(), out, flags))
        << "in:\n"
        << google::protobuf::Utf8Format(token);
  }
  if (!token.reading_parts().empty()) {
    out->append("\treading:");
    ABSL_RETURN_IF_ERROR(ToString(token.reading_parts(), out, flags))
        << "in:\n"
        << google::protobuf::Utf8Format(token);
  }
  const auto add = [&](absl::string_view key, absl::string_view value) {
    absl::StrAppend(out, "\t", key, ":", value);
  };
  if (token.has_preceding_space()) add("has_preceding_space", "true");
  switch (token.token_type()) {
    case Token::COMPOUND:
      add("token_type", "COMPOUND");
      break;
    case Token::COMPOUND_PREFER_TAGS:
      add("token_type", "COMPOUND_PREFER_TAGS");
      break;
    case Token::LITERAL:
      add("token_type", "LITERAL");
      break;
    case Token::PASSTHROUGH:
      add("token_type", "PASSTHROUGH");
      break;
    case Token::TOKEN:
      // Required for exhaustive switch.
    case Token_TokenType_Token_TokenType_INT_MIN_SENTINEL_DO_NOT_USE_:
    case Token_TokenType_Token_TokenType_INT_MAX_SENTINEL_DO_NOT_USE_:
      break;
  }

  if (token.eos() && (flags & LTSV_OUTPUT_SKIP_EOS) == 0) add("eos", "true");
  if ((flags & LTSV_OUTPUT_SKIP_MECAB_ATTRIBUTES) == 0) {
    if (!token.pos().empty()) add("pos", token.pos());
    if (token.cost() != 0) add("cost", absl::StrCat(token.cost()));
    if (token.lid() != 0) add("lid", absl::StrCat(token.lid()));
    if (token.rid() != 0) add("rid", absl::StrCat(token.rid()));
  }

  if (!token.semiotic_types().empty()) {
    add("semiotic_types",
        absl::StrJoin(token.semiotic_types(), ",",
                      [](std::string* out, int semiotic_type) {
                        out->append(Token::SemioticType_Name(semiotic_type));
                      }));
  }

  if (!token.tags().empty()) {
    add("tags", absl::StrJoin(token.tags(), ",", [](std::string* out, int tag) {
          absl::string_view name = Token::DictionaryTag_Name(tag);
          absl::ConsumePrefix(&name, "TAG_");
          absl::StrAppend(out, name);
        }));
  }

  if (token.keep()) add("keep", "true");

  if ((flags & LTSV_OUTPUT_SKIP_SUMMARY) == 0 && !token.summary().empty())
    add("summary", token.summary());
  return absl::OkStatus();
}

absl::Status ToLTSV(const AnnotatedSentence& sentence, std::string* out,
                    int flags) {
  for (const auto& token : sentence.tokens()) {
    ABSL_RETURN_IF_ERROR(ToLTSV(token, out, flags))
        << "in:\n"
        << google::protobuf::Utf8Format(sentence);
    *out += '\n';
  }
  return absl::OkStatus();
}

absl::StatusOr<std::string> ToLTSV(const AnnotatedSentence& sentence,
                                   int flags) {
  std::string result;
  ABSL_RETURN_IF_ERROR(ToLTSV(sentence, &result, flags));
  return result;
}

absl::StatusOr<std::string> ToLTSV(const TrainingCorpus& corpus, int flags) {
  std::string result;
  bool prev_eos = false;
  for (const auto& sentence : corpus.sentences()) {
    if (sentence.tokens().empty()) continue;
    const bool eos = (flags & LTSV_OUTPUT_SKIP_EOS) == 0 &&
                     sentence.tokens(sentence.tokens_size() - 1).eos();
    if (prev_eos && !sentence.tokens(0).eos()) result += '\n';
    ABSL_RETURN_IF_ERROR(ToLTSV(sentence, &result, flags));
    if (!eos) result += '\n';
    prev_eos = eos;
  }
  return result;
}

}  // namespace mecari
