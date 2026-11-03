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

#ifndef MECARI_SEMIOTIC_JAPANESE_SEMIOTIC_TYPE_H_
#define MECARI_SEMIOTIC_JAPANESE_SEMIOTIC_TYPE_H_

#include <cstdint>
#include <iosfwd>
#include <ostream>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"

namespace mecari {

enum class JapaneseSemioticType : std::uint8_t {
  NONE = 0,

  // An integer, using Arabic numbers, Kanji, or both, e.g. 3万.
  INTEGER = 1,

  // A decimal number, possibly with a quantity, e.g. 3.9万.
  DECIMAL = 2,

  // Digit sequence where 0 is verbalized as ぜろ.
  DIGITS = 3,

  // Digit sequence where 0 is verbalized as れー.
  DIGITS_ZERO_REI = 4,

  // Digit sequence where 0 is verbalized as まる.
  DIGITS_ZERO_MARU = 5,

  // Digit sequence where digits are verbalized in "Engrish", e.g.
  // 5 is verbalized as ふぁいぶ.
  DIGITS_EN = 6,

  // Fraction, such as 2/3 or 1⅔.
  // Example verbalization for "2 4/9": に と きゅー ぶん の よん.
  FRACTION = 7,

  // Time of day, verbalized as 24h.
  TIME_OF_DAY_24 = 8,

  // Time of day, verbalized as 12h with PM/AM (ごご/ごぜん).
  TIME_OF_DAY_12 = 9,

  // Various date formats:
  DATE_DM = 10,
  DATE_MD = 11,
  DATE_MY = 12,
  DATE_YM = 13,
  DATE_YMD = 14,
  DATE_DMY = 15,
  DATE_MDY = 16,
  DATE_RYMD = 17,

  // Integer ratio, such as 16:9.
  RATIO = 18,

  // Monetary amounts, such as $300.
  MONEY = 19,                          // four dollars and two cents
  MONEY_AS_DECIMAL = 20,               // four point zero two dollars
  MONEY_WITH_COUNTRY = 21,             // four US dollars and two cents
  MONEY_WITH_COUNTRY_AS_DECIMAL = 22,  // four point zero two US dollars

  // Digits with non-elongated final 2 or 5.
  DIGITS_S = 23,
  DIGITS_ZERO_REI_S = 24,
  DIGITS_ZERO_MARU_S = 25,
  DECIMAL_S = 26,

  // Base prefixed digits. Supported formats:
  // 1. Binary: 0b100101
  // 2. Octal: 0o7654321
  // 3. Hexadecimal: 0x10AF
  BASE_PREFIXED_DIGITS = 27,

  // A list of years, e.g. 1966、1970、1978.
  YEARS_LIST = 28,
};

inline absl::string_view JapaneseSemioticTypeString(
    JapaneseSemioticType semiotic_type) {
  // clang-format off
  switch (semiotic_type) {
    case JapaneseSemioticType::NONE: return "NONE";
    case JapaneseSemioticType::BASE_PREFIXED_DIGITS:
      return "BASE_PREFIXED_DIGITS";
    case JapaneseSemioticType::INTEGER: return "INTEGER";
    case JapaneseSemioticType::DECIMAL: return "DECIMAL";
    case JapaneseSemioticType::DECIMAL_S: return "DECIMAL_S";
    case JapaneseSemioticType::DIGITS: return "DIGITS";
    case JapaneseSemioticType::DIGITS_S: return "DIGITS_S";
    case JapaneseSemioticType::DIGITS_ZERO_REI: return "DIGITS_ZERO_REI";
    case JapaneseSemioticType::DIGITS_ZERO_REI_S: return "DIGITS_ZERO_REI_S";
    case JapaneseSemioticType::DIGITS_ZERO_MARU: return "DIGITS_ZERO_MARU";
    case JapaneseSemioticType::DIGITS_ZERO_MARU_S: return "DIGITS_ZERO_MARU_S";
    case JapaneseSemioticType::DIGITS_EN: return "DIGITS_EN";
    case JapaneseSemioticType::FRACTION: return "FRACTION";
    case JapaneseSemioticType::TIME_OF_DAY_24: return "TIME_OF_DAY_24";
    case JapaneseSemioticType::TIME_OF_DAY_12: return "TIME_OF_DAY_12";
    case JapaneseSemioticType::DATE_DM: return "DATE_DM";
    case JapaneseSemioticType::DATE_MD: return "DATE_MD";
    case JapaneseSemioticType::DATE_MY: return "DATE_MY";
    case JapaneseSemioticType::DATE_YM: return "DATE_YM";
    case JapaneseSemioticType::DATE_YMD: return "DATE_YMD";
    case JapaneseSemioticType::DATE_DMY: return "DATE_DMY";
    case JapaneseSemioticType::DATE_MDY: return "DATE_MDY";
    case JapaneseSemioticType::DATE_RYMD: return "DATE_RYMD";
    case JapaneseSemioticType::RATIO: return "RATIO";
    case JapaneseSemioticType::MONEY: return "MONEY";
    case JapaneseSemioticType::MONEY_AS_DECIMAL: return "MONEY_AS_DECIMAL";
    case JapaneseSemioticType::MONEY_WITH_COUNTRY: return "MONEY_WITH_COUNTRY";
    case JapaneseSemioticType::MONEY_WITH_COUNTRY_AS_DECIMAL:
      return "MONEY_WITH_COUNTRY_AS_DECIMAL";
    case JapaneseSemioticType::YEARS_LIST: return "YEARS_LIST";
  }
  // clang-format on
}

inline std::ostream& operator<<(std::ostream& out,
                                const JapaneseSemioticType& semiotic_type) {
  return out << JapaneseSemioticTypeString(semiotic_type);
}

inline absl::StatusOr<JapaneseSemioticType> JapaneseTokenToNodeSemioticType(
    int semiotic_type) {
  switch (semiotic_type) {
      // clang-format off
    case Token::INTEGER: return JapaneseSemioticType::INTEGER;
    case Token::DECIMAL: return JapaneseSemioticType::DECIMAL;
    case Token::DECIMAL_S: return JapaneseSemioticType::DECIMAL_S;
    case Token::DIGITS: return JapaneseSemioticType::DIGITS;
    case Token::DIGITS_S: return JapaneseSemioticType::DIGITS_S;
    case Token::DIGITS_ZERO_REI: return JapaneseSemioticType::DIGITS_ZERO_REI;
    case Token::DIGITS_ZERO_REI_S:
      return JapaneseSemioticType::DIGITS_ZERO_REI_S;
    case Token::DIGITS_ZERO_MARU: return JapaneseSemioticType::DIGITS_ZERO_MARU;
    case Token::DIGITS_ZERO_MARU_S:
      return JapaneseSemioticType::DIGITS_ZERO_MARU_S;
    case Token::DIGITS_EN: return JapaneseSemioticType::DIGITS_EN;
    case Token::FRACTION: return JapaneseSemioticType::FRACTION;
    case Token::TIME_OF_DAY_24: return JapaneseSemioticType::TIME_OF_DAY_24;
    case Token::TIME_OF_DAY_12: return JapaneseSemioticType::TIME_OF_DAY_12;
    case Token::RATIO: return JapaneseSemioticType::RATIO;
    case Token::BASE_PREFIXED_DIGITS:
      return JapaneseSemioticType::BASE_PREFIXED_DIGITS;
    // YEARS_LIST cannot be specified via the Token annotation.
    // clang-format on
    default:
      return absl::InvalidArgumentError(
          absl::StrCat("Invalid semiotic type: ", semiotic_type));
  }
}

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_JAPANESE_SEMIOTIC_TYPE_H_
