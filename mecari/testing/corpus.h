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

#ifndef MECARI_TESTING_CORPUS_H_
#define MECARI_TESTING_CORPUS_H_

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <ostream>

#include "absl/status/status_matchers.h"
#include "absl/strings/escaping.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "google/protobuf/text_format.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {

Token* AddEntry(absl::string_view surface, absl::string_view prons,
                std::initializer_list<std::uint32_t> lex_accent_types,
                TextDictionary* dictionary);

Token* AddEntry(absl::string_view surface, absl::string_view prons,
                std::initializer_list<std::uint32_t> lex_accent_types,
                std::initializer_list<Token::DictionaryTag> tags,
                TextDictionary* dictionary);

inline Token* AddEntry(absl::string_view surface, absl::string_view prons,
                       TextDictionary* dictionary) {
  return AddEntry(surface, prons, {}, dictionary);
}

Token* AddToken(absl::string_view surface, absl::string_view prons,
                AnnotatedSentence* sentence);

std::ostream& operator<<(std::ostream& os, const mecari::TextDictionary& dict);
std::ostream& operator<<(std::ostream& os,
                         const mecari::TrainingCorpus& corpus);

}  // namespace mecari

#endif  // MECARI_TESTING_CORPUS_H_
