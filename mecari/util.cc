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

#include "mecari/util.h"

#include <cstddef>

#include "absl/strings/ascii.h"
#include "absl/strings/string_view.h"
#include "subako_nlp/unicode/utf8_decode.h"
#include "unicode/uchar.h"
#include "unicode/uscript.h"
#include "unicode/utypes.h"

namespace mecari_util {

namespace {

using ::subako_nlp::DecodeUtf8;
using ::subako_nlp::UnsafeLastUtf8CodePointSlice;

}  // namespace

bool IsMultipleScripts(absl::string_view text) {
  std::size_t cp_len;
  UErrorCode err = UErrorCode::U_ZERO_ERROR;
  UScriptCode script = USCRIPT_INHERITED;
  while (!text.empty() &&
         (script == USCRIPT_INHERITED || script == USCRIPT_COMMON)) {
    const char32_t code_point = DecodeUtf8(text, &cp_len);
    text.remove_prefix(cp_len);
    script = uscript_getScript(code_point, &err);
  }
  while (!text.empty()) {
    const char32_t code_point = DecodeUtf8(text, &cp_len);
    text.remove_prefix(cp_len);
    const UScriptCode cp_script = uscript_getScript(code_point, &err);
    if (cp_script != script && cp_script != USCRIPT_INHERITED &&
        cp_script != USCRIPT_COMMON) {
      return true;
    }
  }
  return false;
}

bool IsCaseSensitive(absl::string_view text) {
  while (!text.empty()) {
    std::size_t len;
    const char32_t code_point = DecodeUtf8(text, &len);
    text.remove_prefix(len);
    if (u_hasBinaryProperty(code_point, UCHAR_CASE_SENSITIVE)) return true;
  }
  return false;
}

bool IsAllCaps(absl::string_view text) {
  while (!text.empty()) {
    std::size_t len;
    const char32_t code_point = DecodeUtf8(text, &len);
    text.remove_prefix(len);
    if (!u_hasBinaryProperty(code_point, UCHAR_UPPERCASE)) return false;
  }
  return true;
}

bool IsAsciiVowel(char ch) {
  const char c = absl::ascii_toupper(ch);
  return c == 'A' || c == 'E' || c == 'I' || c == 'O' || c == 'U' || c == 'Y';
}

bool IsNonSpaceSegmentedScript(UScriptCode script) {
  return script == UScriptCode::USCRIPT_HAN ||
         script == UScriptCode::USCRIPT_HIRAGANA ||
         script == UScriptCode::USCRIPT_JAPANESE ||
         script == UScriptCode::USCRIPT_KATAKANA ||
         script == UScriptCode::USCRIPT_KATAKANA_OR_HIRAGANA ||
         script == UScriptCode::USCRIPT_THAI ||
         script == UScriptCode::USCRIPT_LAO ||
         script == UScriptCode::USCRIPT_KHMER ||
         script == UScriptCode::USCRIPT_MYANMAR;
}

// NB: This definition must match `char_category.cc`.
bool IsWhitespace(char32_t cp) { return u_isUWhiteSpace(cp); }

absl::string_view StripTrailingWhitespace(absl::string_view input) {
  while (!input.empty()) {
    std::size_t cp_len;
    const char32_t cp =
        DecodeUtf8(UnsafeLastUtf8CodePointSlice(input), &cp_len);
    if (!IsWhitespace(cp)) return input;
    input.remove_suffix(cp_len);
  }
  return input;
}

absl::string_view StripLeadingWhitespace(absl::string_view input) {
  while (!input.empty()) {
    std::size_t cp_len;
    const char32_t cp = DecodeUtf8(input, &cp_len);
    if (!IsWhitespace(cp)) return input;
    input.remove_prefix(cp_len);
  }
  return input;
}

}  // namespace mecari_util
