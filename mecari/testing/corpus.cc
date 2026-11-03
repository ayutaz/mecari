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

#include "mecari/testing/corpus.h"

#include <cstdint>
#include <initializer_list>
#include <ostream>

#include "absl/log/check.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "google/protobuf/io/zero_copy_stream_impl.h"
#include "google/protobuf/text_format.h"
#include "mecari/corpus.pb.h"
#include "subako_nlp/textproto/textproto_print.h"

namespace mecari {

Token* AddEntry(absl::string_view surface, absl::string_view prons,
                std::initializer_list<std::uint32_t> lex_accent_types,
                TextDictionary* dictionary) {
  auto& entry = *dictionary->add_entries();
  entry.set_surface(surface);
  for (const absl::string_view pron : absl::StrSplit(prons, ' ')) {
    auto& pron_part = *entry.add_pron_parts();
    pron_part.set_pron(pron);
  }
  CHECK(lex_accent_types.size() == 0 || entry.pron_parts_size() == 1);
  for (auto accent : lex_accent_types)
    entry.mutable_pron_parts(0)->add_lex_accent_type(accent);
  return &entry;
}

Token* AddEntry(absl::string_view surface, absl::string_view prons,
                std::initializer_list<std::uint32_t> lex_accent_types,
                std::initializer_list<Token::DictionaryTag> tags,
                TextDictionary* dictionary) {
  auto* token = AddEntry(surface, prons, lex_accent_types, dictionary);
  token->mutable_tags()->Reserve(tags.size());
  for (const auto tag : tags) token->add_tags(tag);
  return token;
}

Token* AddToken(absl::string_view surface, absl::string_view prons,
                AnnotatedSentence* sentence) {
  auto* token = sentence->add_tokens();
  token->set_surface(surface);
  for (const absl::string_view pron : absl::StrSplit(prons, ' ')) {
    auto& pron_part = *token->add_pron_parts();
    pron_part.set_pron(pron);
  }
  return token;
}

std::ostream& operator<<(std::ostream& os, const TextDictionary& dict) {
  google::protobuf::TextFormat::Printer printer;
  printer.SetUseUtf8StringEscaping(true);
  QCHECK(subako_nlp::RegisterSingleLineFieldValuePrinter(
      *TextDictionary::descriptor()->FindFieldByNumber(
          TextDictionary::kEntriesFieldNumber),
      &printer));
  os.put('\n');
  google::protobuf::io::OstreamOutputStream out(&os);
  printer.Print(dict, &out);
  return os;
}

std::ostream& operator<<(std::ostream& os, const TrainingCorpus& corpus) {
  google::protobuf::TextFormat::Printer printer;
  printer.SetUseUtf8StringEscaping(true);
  QCHECK(subako_nlp::RegisterSingleLineFieldValuePrinter(
      *AnnotatedSentence::descriptor()->FindFieldByNumber(
          AnnotatedSentence::kTokensFieldNumber),
      &printer));
  os.put('\n');
  google::protobuf::io::OstreamOutputStream out(&os);
  printer.Print(corpus, &out);
  return os;
}

}  // namespace mecari
