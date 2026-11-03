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

#ifndef MECARI_UTIL_H_
#define MECARI_UTIL_H_

#include <cstdint>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/strings/string_view.h"
#include "unicode/uchar.h"
#include "unicode/uscript.h"

namespace mecari_util {

// Whether the code point is a Unicode combining mark (U+20D0..U+20F0).
inline bool IsCombiningMark(char32_t c) {
  return c >= U'\x20D0' && c <= U'\x20F0';
}

// Whether the code point is a text/emoji variation selector (U+FE00..U+FE0F).
inline bool IsVariationSelector(char32_t c) {
  return c >= U'\xFE00' && c <= U'\xFE0F';
}

// Whether the code point is an Emoji modifier (U+1F3FB..U+1F3FF).
inline bool IsEmojiModifier(char32_t c) {
  return c >= U'\x1F3FB' && c <= U'\x1F3FF';
}

// Whether the code point is an Emoji tag code point.
// Tag code points are U+E0020..U+E0040 and U+E005B..U+E007F.
inline bool IsEmojiTag(char32_t c) {
  return (c >= U'\xE0020' && c <= U'\xE0040') ||
         (c >= U'\xE005B' && c <= U'\xE007F');
}

// Whether the text contains code points of more than 1 script (ignoring
// USCRIPT_INHERITED and USCRIPT_COMMON).
bool IsMultipleScripts(absl::string_view text);

// Whether the text contains any code points that are "case-sensitive"
// (modifiable by case conversions).
bool IsCaseSensitive(absl::string_view text);

// Whether all the codepoint in text are uppercase (UCHAR_UPPERCASE).
bool IsAllCaps(absl::string_view text);

bool IsAsciiVowel(char ch);

// Returns true when the arguments are a lowercase Unicode category
// and an uppercase Unicode category.
inline bool IsLowerThenUpper(std::int8_t category_1, std::int8_t category_2) {
  return category_1 == U_LOWERCASE_LETTER &&
         (category_2 == U_UPPERCASE_LETTER || category_2 == U_TITLECASE_LETTER);
}

// Returns true if this script is used by a language that does not require
// spaces between words.
bool IsNonSpaceSegmentedScript(UScriptCode script);

// Whether the code point is considered whitespace by Mecari.
//
// This matches the Unicode `White_Space` binary property (ICU
// `u_isUWhiteSpace`) and the definition in `char_category.cc`.
bool IsWhitespace(char32_t cp);

// Strips Unicode whitespace according to what Mecari considers whitespace.
absl::string_view StripTrailingWhitespace(absl::string_view input);
absl::string_view StripLeadingWhitespace(absl::string_view input);
inline absl::string_view StripWhitespace(absl::string_view input) {
  return StripTrailingWhitespace(StripLeadingWhitespace(input));
}

}  // namespace mecari_util

#endif  // MECARI_UTIL_H_
