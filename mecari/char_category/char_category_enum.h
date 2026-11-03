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

#ifndef MECARI_CHAR_CATEGORY_CHAR_CATEGORY_ENUM_H_
#define MECARI_CHAR_CATEGORY_CHAR_CATEGORY_ENUM_H_

namespace mecari {

// Unicode prop is too fine-graded and we want to encode one type
// into printable ASCII character type. So we define mecari's character
// category as a mixture of Unicode prop and category.
//
// If prop is either (Latin, Han, Hiragana, Katakana, Hangul, Greek, Cyrillic)
//    and category is (Letter(L?) or Number(N?))
//   -> Use PropName_L or PropName_N.
// else
//   -> Use Unicode Category.
//
// The definition is found in
// http://www.unicode.org/Public/UNIDATA/Scripts.txt
//
// Example:
// 3041..3096    ; Hiragana # Lo  [86] ...
// RangeStart..RangeEnd  ; PropName # Short_category_name.
enum CharacterCategory {
  // PropName + Short Category (L:letter, N:Number)
  U_Latin_L,
  U_Latin_N,
  U_Han_L,
  U_Han_N,
  U_Hangul_L,
  U_Hiragana_L,
  U_Katakana_L,
  U_Cyrillic_L,
  U_Greek_L,
  U_Greek_N,

  // Other.
  U_General_Cc,  // control.
  U_General_Cf,  // format.

  // Letter.
  U_General_L,   // letter. (L& in Script.txt).
  U_General_Lm,  // modifier.
  U_General_Lo,  // other.

  // Mark.
  U_General_Mc,  // spacing combining.
  U_General_Me,  // enclosing.
  U_General_Mn,  // non spacing.

  // Number.
  U_General_Nd,  // digit.
  U_General_Nl,  // letter.
  U_General_No,  // other.

  // Punctuation.
  U_General_Pc,  // connector.
  U_General_Pd,  // dash.
  U_General_Pe,  // close.
  U_General_Pf,  // final quote.
  U_General_Pi,  // initial quote.
  U_General_Po,  // other.
  U_General_Ps,  // open.

  // Symbol.
  U_General_Sc,  // currency.
  U_General_Sk,  // modifier.
  U_General_Sm,  // math.
  U_General_So,  // other.

  // Separator.
  U_General_Zl,   // line.
  U_General_Zp,   // paragraph.
  U_White_Space,  // whitespace (renamed from U_General_Zs).

  // Other. undefined.
  U_General_Other,
};

}  // namespace mecari

#endif  // MECARI_CHAR_CATEGORY_CHAR_CATEGORY_ENUM_H_
