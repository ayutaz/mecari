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

#include "mecari/lexicon/japanese_dictionary_tag.h"

#include <initializer_list>
#include <ostream>
#include <string>

#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"

namespace mecari {

absl::string_view JapaneseDictionaryTagString(JapaneseDictionaryTag tag) {
  // clang-format off
  switch (tag) {
    case JapaneseDictionaryTag::UNKNOWN: return "TAG_UNKNOWN";
    case JapaneseDictionaryTag::VERBATIM: return "VERBATIM";
    case JapaneseDictionaryTag::EMOJI: return "EMOJI";
    case JapaneseDictionaryTag::EMOJI_CONCISE: return "EMOJI_CONCISE";
    default: return "TAG_UNKNOWN";
  }
  // clang-format on
}

JapaneseDictionaryTagMaskType JapaneseDictionaryTagsMask(
    std::initializer_list<JapaneseDictionaryTag> tags) {
  JapaneseDictionaryTagMaskType result = 0;
  for (const JapaneseDictionaryTag tag : tags)
    result |= static_cast<JapaneseDictionaryTagMaskType>(tag);
  return result;
}

std::string JapaneseDictionaryTagsString(JapaneseDictionaryTagMaskType tags) {
  std::string out;
  if (tags != 0) {
    while (true) {
      const JapaneseDictionaryTagMaskType tag = tags & ~(tags - 1);
      absl::StrAppend(&out, JapaneseDictionaryTagString(
                                static_cast<JapaneseDictionaryTag>(tag)));
      tags &= ~tag;
      if (tags == 0) break;
      absl::StrAppend(&out, ", ");
    }
  }
  return out;
}

std::ostream& operator<<(std::ostream& out,
                         const JapaneseDictionaryTag& semiotic_type) {
  return out << JapaneseDictionaryTagString(semiotic_type);
}
}  // namespace mecari
