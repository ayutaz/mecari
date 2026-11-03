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

#include "mecari/japanese_moras.h"

#include <cstddef>
#include <string>
#include <vector>

#include "absl/strings/string_view.h"
#include "subako_nlp/unicode/utf8_decode.h"

namespace mecari {

namespace {

using ::subako_nlp::DecodeUtf8;
using ::subako_nlp::UnsafeFirstUtf8CodePoint;
using ::subako_nlp::UnsafeLastUtf8CodePoint;

bool IsKana(char32_t c) {
  return (c >= U'ぁ' && c <= U'ゖ') || (c >= U'ァ' && c <= U'ヺ') || c == U'ー';
}

bool IsYoon(char32_t c) {
  return c == U'ぁ' || c == U'ぃ' || c == U'ぅ' || c == U'ぇ' || c == U'ぉ' ||
         c == U'ゎ' || c == U'ゃ' || c == U'ゅ' || c == U'ょ' || c == U'ァ' ||
         c == U'ィ' || c == U'ゥ' || c == U'ェ' || c == U'ォ' || c == U'ヮ' ||
         c == U'ャ' || c == U'ュ' || c == U'ョ';
}

bool IsNoYoonAfter(char32_t c) {
  return IsYoon(c) || c == U'ー' || c == U'ッ' || c == U'ン' || c == U'っ' ||
         c == U'ん';
}

}  // namespace

void MoraIterator::Next() {
  while (true) {
    if (input_.empty()) {
      // We use `nullptr` as the end tag.
      input_ = {};
      return;
    }
    size_t mblen;
    const char32_t w = DecodeUtf8(input_, &mblen);
    if (IsKana(w)) {  // Hiragana, Katakana or ー
      cur_ = absl::string_view(input_.data(), mblen);
      input_.remove_prefix(mblen);
      if (!IsNoYoonAfter(w) && !input_.empty()) {
        const char32_t next = DecodeUtf8(input_, &mblen);
        if (IsYoon(next)) {
          cur_ = absl::string_view(cur_.data(), cur_.size() + mblen);
          input_.remove_prefix(mblen);
        }
      }
      break;
    } else if (non_mora_handling_ != kOmitNonMora) {
      size_t non_mora_len = mblen;
      if (non_mora_handling_ == kYieldNonMoraAsContiguousSpans) {
        while (non_mora_len < input_.size()) {
          const char32_t cp = DecodeUtf8(input_.substr(non_mora_len), &mblen);
          if (IsKana(cp)) break;
          non_mora_len += mblen;
        }
      }
      cur_ = absl::string_view(input_.data(), non_mora_len);
      input_.remove_prefix(non_mora_len);
      break;
    }
    input_.remove_prefix(mblen);
  }
}

void AppendAsMoras(absl::string_view pron, bool keep_all_chars,
                   std::vector<std::string>* results) {
  MoraIterator it{pron, keep_all_chars
                            ? MoraIterator::kYieldNonMoraAsContiguousSpans
                            : MoraIterator::kOmitNonMora};
  if (it.AtEnd()) return;

  absl::string_view first_mora = *it;
  if (results->empty() || first_mora.size() != 3 ||
      !IsYoon(UnsafeFirstUtf8CodePoint(first_mora))) {
    results->push_back(std::string(first_mora));
  } else {
    const char32_t last = UnsafeLastUtf8CodePoint(results->back());
    if (!IsKana(last) || IsNoYoonAfter(last)) {
      results->push_back(std::string(first_mora));
    } else {
      results->back().append(first_mora.data(), first_mora.size());
    }
  }
  ++it;

  for (; !it.AtEnd(); ++it) {
    results->push_back(std::string(*it));
  }
}

}  // namespace mecari
