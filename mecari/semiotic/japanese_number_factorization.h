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

#ifndef MECARI_SEMIOTIC_JAPANESE_NUMBER_FACTORIZATION_H_
#define MECARI_SEMIOTIC_JAPANESE_NUMBER_FACTORIZATION_H_

#include <array>
#include <cstddef>

#include "absl/types/span.h"

namespace mecari {

constexpr std::size_t kMaxCardinalDigits = 20;

// The factor (verbalized powers of 10) for each digit position:
extern const std::array<int, kMaxCardinalDigits> kDigitFactorization;

// Returns kanji's digit value, or -1 if the given code point is not a kanji
// digit.
inline int ToKanjiDigit(char32_t code_point) {
  // clang-format off
  switch (code_point) {
    case U'零':
    case U'〇': return 0;
    case U'一':
    case U'壱': return 1;
    case U'二':
    case U'弐': return 2;
    case U'三':
    case U'参': return 3;
    case U'四': return 4;
    case U'五': return 5;
    case U'六': return 6;
    case U'七': return 7;
    case U'八': return 8;
    case U'九': return 9;
    default: return -1;
  }
  // clang-format on
}

inline bool IsKanjiDigit(char32_t code_point) {
  return ToKanjiDigit(code_point) != -1;
}

// Returns kanji's power factor (as the power of 10), or -1 if the given code
// point is not a kanji power.
inline int ToKanjiPower(char32_t code_point) {
  // clang-format off
  switch (code_point) {
    case U'十':
    case U'拾': return 1;
    case U'百': return 2;
    case U'千': return 3;
    case U'万':
    case U'萬': return 4;
    case U'億': return 8;
    case U'兆': return 12;
    case U'京': return 16;
    default: return -1;
  }
  // clang-format on
}

inline bool IsKanjiPower(char32_t code_point) {
  return ToKanjiPower(code_point) != -1;
}

inline bool IsArabicDigit(char32_t code_point) {
  return code_point >= U'0' && code_point <= U'9';
}

inline int ToArabicDigit(char32_t code_point) {
  return IsArabicDigit(code_point) ? code_point - U'0' : -1;
}

inline int ToDigitArabicOrKanji(char32_t code_point) {
  int digit = ToArabicDigit(code_point);
  if (digit == -1) digit = ToKanjiDigit(code_point);
  return digit;
}

inline bool IsDigitArabicOrKanji(char32_t code_point) {
  return IsArabicDigit(code_point) || IsKanjiDigit(code_point);
}

inline bool IsDigitGroupSeparator(char32_t code_point) {
  return code_point == U',' || code_point == U'、' || code_point == U' ';
}

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_JAPANESE_NUMBER_FACTORIZATION_H_
