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

#ifndef MECARI_LEXICON_JAPANESE_DICTIONARY_TAG_H_
#define MECARI_LEXICON_JAPANESE_DICTIONARY_TAG_H_

#include <cstdint>
#include <initializer_list>
#include <iosfwd>
#include <ostream>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"

namespace mecari {

enum class JapaneseDictionaryTag : std::uint8_t {
  UNKNOWN = 0,             // for forward-compatibility
  VERBATIM = 1,            // e.g. !{かんたんふ}
  EMOJI = 1 << 1,          // e.g. ✅{しろぬき の ちぇっく}
  EMOJI_CONCISE = 1 << 2,  // e.g. ✅{ちぇっく}
};

using JapaneseDictionaryTagMaskType = std::uint8_t;

JapaneseDictionaryTagMaskType JapaneseDictionaryTagsMask(
    std::initializer_list<JapaneseDictionaryTag> tags);

std::string JapaneseDictionaryTagsString(JapaneseDictionaryTagMaskType tags);

absl::string_view JapaneseDictionaryTagString(JapaneseDictionaryTag tag);

std::ostream& operator<<(std::ostream& out,
                         const JapaneseDictionaryTag& semiotic_type);

inline absl::StatusOr<JapaneseDictionaryTag> JapaneseDictionaryTagFromProto(
    int proto_dictionary_tag) {
  switch (proto_dictionary_tag) {
      // clang-format off
    case Token::TAG_VERBATIM: return JapaneseDictionaryTag::VERBATIM;
    case Token::TAG_EMOJI: return JapaneseDictionaryTag::EMOJI;
    case Token::TAG_EMOJI_CONCISE: return JapaneseDictionaryTag::EMOJI_CONCISE;
    // clang-format on
    default:
      return absl::InvalidArgumentError(
          absl::StrCat("Invalid dictionary tag: ", proto_dictionary_tag));
  }
}

inline Token::DictionaryTag JapaneseDictionaryTagToProto(
    JapaneseDictionaryTag tag) {
  // clang-format off
  switch (tag) {
    case JapaneseDictionaryTag::UNKNOWN: return Token::TAG_UNKNOWN;
    case JapaneseDictionaryTag::VERBATIM: return Token::TAG_VERBATIM;
    case JapaneseDictionaryTag::EMOJI: return Token::TAG_EMOJI;
    case JapaneseDictionaryTag::EMOJI_CONCISE: return Token::TAG_EMOJI_CONCISE;
  }
  // clang-format on
}

}  // namespace mecari

#endif  // MECARI_LEXICON_JAPANESE_DICTIONARY_TAG_H_
