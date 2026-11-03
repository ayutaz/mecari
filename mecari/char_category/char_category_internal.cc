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

#include "mecari/char_category/char_category_internal.h"

#include <cstdint>

#include "mecari/char_category/char_category_enum.h"
#include "unicode/uchar.h"
#include "unicode/uscript.h"
#include "unicode/utypes.h"

namespace mecari {
namespace char_category_internal {

int ComputeCharacterCategoryWithIcu(char32_t c) {
  // Whitespace: Characters with the Unicode White_Space binary property map to
  // U_White_Space.
  if (u_isUWhiteSpace(c)) {
    return U_White_Space;
  }

  UErrorCode status = U_ZERO_ERROR;
  const UScriptCode script = uscript_getScript(c, &status);
  const int8_t type = u_charType(c);

  const bool is_letter =
      (type == U_UPPERCASE_LETTER || type == U_LOWERCASE_LETTER ||
       type == U_TITLECASE_LETTER || type == U_MODIFIER_LETTER ||
       type == U_OTHER_LETTER);
  const bool is_number = (type == U_DECIMAL_DIGIT_NUMBER ||
                          type == U_LETTER_NUMBER || type == U_OTHER_NUMBER);

  if (is_letter || is_number) {
    switch (script) {
      case USCRIPT_LATIN:
        if (is_letter) return U_Latin_L;
        if (is_number) return U_Latin_N;
        break;
      case USCRIPT_HAN:
        if (is_letter) return U_Han_L;
        if (is_number) return U_Han_N;
        break;
      case USCRIPT_HIRAGANA:
        if (is_letter) return U_Hiragana_L;
        break;
      case USCRIPT_KATAKANA:
        if (is_letter) return U_Katakana_L;
        break;
      case USCRIPT_HANGUL:
        if (is_letter) return U_Hangul_L;
        break;
      case USCRIPT_GREEK:
        if (is_letter) return U_Greek_L;
        if (is_number) return U_Greek_N;
        break;
      case USCRIPT_CYRILLIC:
        if (is_letter) return U_Cyrillic_L;
        break;
      default:
        break;
    }
  }

  switch (type) {
    case U_UPPERCASE_LETTER:
    case U_LOWERCASE_LETTER:
    case U_TITLECASE_LETTER:
      return U_General_L;
    case U_MODIFIER_LETTER:
      return U_General_Lm;
    case U_OTHER_LETTER:
      return U_General_Lo;
    case U_NON_SPACING_MARK:
      return U_General_Mn;
    case U_COMBINING_SPACING_MARK:
      return U_General_Mc;
    case U_ENCLOSING_MARK:
      return U_General_Me;
    case U_DECIMAL_DIGIT_NUMBER:
      return U_General_Nd;
    case U_LETTER_NUMBER:
      return U_General_Nl;
    case U_OTHER_NUMBER:
      return U_General_No;
    case U_CONNECTOR_PUNCTUATION:
      return U_General_Pc;
    case U_DASH_PUNCTUATION:
      return U_General_Pd;
    case U_START_PUNCTUATION:
      return U_General_Ps;
    case U_END_PUNCTUATION:
      return U_General_Pe;
    case U_INITIAL_PUNCTUATION:
      return U_General_Pi;
    case U_FINAL_PUNCTUATION:
      return U_General_Pf;
    case U_OTHER_PUNCTUATION:
      return U_General_Po;
    case U_CONTROL_CHAR:
      return U_General_Cc;
    case U_FORMAT_CHAR:
      return U_General_Cf;
    case U_CURRENCY_SYMBOL:
      return U_General_Sc;
    case U_MODIFIER_SYMBOL:
      return U_General_Sk;
    case U_MATH_SYMBOL:
      return U_General_Sm;
    case U_OTHER_SYMBOL:
      return U_General_So;
    case U_LINE_SEPARATOR:
      return U_General_Zl;
    case U_PARAGRAPH_SEPARATOR:
      return U_General_Zp;
    case U_SPACE_SEPARATOR:
      return U_White_Space;
    default:
      return U_General_Other;
  }
}

}  // namespace char_category_internal
}  // namespace mecari
