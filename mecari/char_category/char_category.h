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

#ifndef MECARI_CHAR_CATEGORY_CHAR_CATEGORY_H_
#define MECARI_CHAR_CATEGORY_CHAR_CATEGORY_H_

#include "absl/base/optimization.h"
#include "mecari/char_category/char_category_bmp_table.h"
#include "mecari/char_category/char_category_enum.h"
#include "mecari/char_category/char_category_internal.h"

namespace mecari {

constexpr char CharacterCategoryAsChar(int n) { return 'A' + n; }

constexpr int CharacterCategoryAsEnum(char c) {
  return static_cast<int>(c) - 'A';
}

inline int GetCharacterCategoryAsEnum(char32_t c) {
  if (ABSL_PREDICT_TRUE(c < 65536)) {
    return char_category_internal::kCharacterCategoryBmpTable[c];
  }
  return char_category_internal::ComputeCharacterCategoryWithIcu(c);
}

inline char GetCharacterCategoryAsChar(char32_t c) {
  return CharacterCategoryAsChar(GetCharacterCategoryAsEnum(c));
}

// Whether the category-as-char is a Unicode `L` category.
inline bool CharCategoryIsLetter(char c) {
  return c == CharacterCategoryAsChar(U_Latin_L) ||
         c == CharacterCategoryAsChar(U_Han_L) ||
         c == CharacterCategoryAsChar(U_Hangul_L) ||
         c == CharacterCategoryAsChar(U_Hiragana_L) ||
         c == CharacterCategoryAsChar(U_Katakana_L) ||
         c == CharacterCategoryAsChar(U_Cyrillic_L) ||
         c == CharacterCategoryAsChar(U_Greek_L) ||
         c == CharacterCategoryAsChar(U_General_L);
}

// Whether the category-as-char is a Unicode `P` category.
inline bool CharCategoryIsPunct(char c) {
  return c == CharacterCategoryAsChar(U_General_Pc) ||
         c == CharacterCategoryAsChar(U_General_Pd) ||
         c == CharacterCategoryAsChar(U_General_Pe) ||
         c == CharacterCategoryAsChar(U_General_Pf) ||
         c == CharacterCategoryAsChar(U_General_Pi) ||
         c == CharacterCategoryAsChar(U_General_Po) ||
         c == CharacterCategoryAsChar(U_General_Ps);
}

// Whether the category-as-char is a Unicode `S` category.
inline bool CharCategoryIsSymbol(char c) {
  return c == CharacterCategoryAsChar(U_General_Sc) ||
         c == CharacterCategoryAsChar(U_General_Sk) ||
         c == CharacterCategoryAsChar(U_General_Sm) ||
         c == CharacterCategoryAsChar(U_General_So);
}

}  // namespace mecari

#endif  // MECARI_CHAR_CATEGORY_CHAR_CATEGORY_H_
