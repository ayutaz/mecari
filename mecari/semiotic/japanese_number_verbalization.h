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

#ifndef MECARI_SEMIOTIC_JAPANESE_NUMBER_VERBALIZATION_H_
#define MECARI_SEMIOTIC_JAPANESE_NUMBER_VERBALIZATION_H_

#include <cstddef>
#include <cstdint>

#include "absl/container/inlined_vector.h"
#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_number_factorization.h"
#include "subako_nlp/unicode/utf8_decode.h"
#include "subako_nlp/unicode/utf8_encode.h"

namespace mecari {

using Digits = absl::InlinedVector<std::uint_fast8_t, kMaxCardinalDigits>;
using DigitsSpan = absl::Span<const std::uint8_t>;

// Returns true if the digits are empty or all 0.
bool IsEmptyOrAllZero(DigitsSpan digits);

// Removes trailing zeros, e.g. {1, 0, 0} => {1}.
DigitsSpan RemoveZeroesTail(DigitsSpan digits);

// Removes leading zeros, e.g. {0, 0, 1} => {1}.
DigitsSpan RemoveLeadingZeroes(DigitsSpan digits);

constexpr PronAndLexAccent kZero = {"ぜろ", 1, "ゼロ"};
constexpr PronAndLexAccent kZeroMaru = {"まる", 0, "丸"};
constexpr PronAndLexAccent kZeroRei = {"れー", 1, "零"};
constexpr PronAndLexAccent kZeroReiReading = {"れい", 1, "零"};

constexpr PronAndLexAccent kTwoLong = {"にー", 1, "二"};
constexpr PronAndLexAccent kTwoShort = {"に", 1, "二"};
constexpr PronAndLexAccent kFiveLong = {"ごー", 1, "五"};
constexpr PronAndLexAccent kFiveShort = {"ご", 1, "五"};

constexpr PronAndLexAccent kSevenShichi = {"しち", 2, "七"};
constexpr PronAndLexAccent kTen = {"じゅー", 1, "十"};
constexpr PronAndLexAccent kTenReading = {"じゅう", 1, "十"};

constexpr PronAndLexAccent kDotTenPron = {"てん", 0, "点"};

// 2 -> {に, 1}
PronAndLexAccent GetNativeDigitPron(int digit, PronType pron_type);

// 2 -> {にー, 1}
PronAndLexAccent GetNativeDigitPronLong(int digit, PronType pron_type);

// 2 -> {ふぁいぶ, 0}
PronAndLexAccent GetEnglishDigitPron(int digit);

// Some of the supported quantities for Decimal verbalization:
constexpr absl::string_view kQuantityHundred = "百";
constexpr absl::string_view kQuantityThousand = "千";
constexpr absl::string_view kQuantityMillion = "百万";
constexpr absl::string_view kQuantityBillion = "十億";
constexpr absl::string_view kQuantityTrillion = "兆";

// 76 -> {{なな, 1}, {じゅー, 1}, {ろく, 2}}
// Internal commas are allowed (, and 、).
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits>>
VerbalizeArabicCardinal(absl::string_view input, PronType pron_type);

// 3万 -> {{さん, 1}, {まん, 0}}
// Internal commas are allowed (, and 、).
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits>>
VerbalizeMixedKanjiCardinal(absl::string_view input, PronType pron_type);

// {7, 6} -> {{なな, 1}, {じゅー, 1}, {ろく, 2}}
// If `zero_rei` is false, 0 is verbalized as ぜろ, otherwise れー.
// Fails only if `num` is greater than the maximum supported cardinal.
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits>>
VerbalizeCardinalFromDigits(DigitsSpan digits, bool zero_rei,
                            PronType pron_type);

// {7, 6} -> {{なな, 1}, {じゅー, 1}, {ろく, 2}}
// If `zero_rei` is false, 0 is verbalized as ぜろ, otherwise れー.
// `num` must be less than or equal to the maximum supported cardinal.
absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits>
UnsafeVerbalizeCardinalFromDigits(DigitsSpan digits, bool zero_rei,
                                  PronType pron_type);

// 76 -> {{なな, 1}, {じゅー, 1}, {ろく, 2}}
// Fails only if `num` is greater than the maximum supported cardinal.
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits>>
VerbalizeCardinal(std::uint32_t num, PronType pron_type);

// Arguments:
//   `quantity`: The "unit" specified as a Kanji number, e.g. 十億.
//   `omit_nil_frac_part`: If the fractional part is zero or empty, it is
//     omitted.
//   `omit_trailing_frac_part_zeroes`: Trailing zeroes are omitted.
//      The last trailing zero is only omitted if `omit_nil_frac_part` is also
//      true.
// Example:
//    4.9 -> {{よん, 1}, {てん, 0}, {きゅー, 1}}
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits>>
VerbalizeDecimalFromDigits(DigitsSpan int_part_view, DigitsSpan frac_part_view,
                           absl::string_view quantity, bool omit_nil_frac_part,
                           bool omit_trailing_frac_part_zeroes,
                           PronType pron_type);

// 4.9 -> {{よん, 1}, {てん, 0}, {きゅー, 1}}
// Integer part may be empty. Fractional part and a dot (.) are required.
// Internal commas are allowed in the integer part only (, and 、).
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits>>
VerbalizeArabicDecimal(absl::string_view number, absl::string_view quantity,
                       bool omit_nil_frac_part,
                       bool omit_trailing_frac_part_zeroes, PronType pron_type);

// "4", "9" -> {{よん, 1}, {てん, 0}, {きゅー, 1}}
// Integer part and quantity may be empty. Fractional part is required.
// Internal commas are allowed in the integer part only (, and 、).
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits>>
VerbalizeArabicDecimal(absl::string_view int_part, absl::string_view frac_part,
                       absl::string_view quantity, bool omit_nil_frac_part,
                       bool omit_trailing_frac_part_zeroes, PronType pron_type);

// 3万.9 -> {{さん, 1}, {まん, 0}, {てん, 0}, {きゅー, 1}}
// Integer part may be empty. Fractional part and a dot (. or ・) are required.
// Internal commas are allowed in the integer part only (, and 、).
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits>>
VerbalizeMixedKanjiDecimal(absl::string_view number, absl::string_view quantity,
                           bool omit_nil_frac_part,
                           bool omit_trailing_frac_part_zeroes,
                           PronType pron_type);

// "3万", "9" -> {{さん, 1}, {まん, 0}, {てん, 0}, {きゅー, 1}}
// Integer part and quantity may be empty. Fractional part is required.
// Internal commas are allowed in the integer part only (, and 、).
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits>>
VerbalizeMixedKanjiDecimal(absl::string_view int_part,
                           absl::string_view frac_part,
                           absl::string_view quantity, bool omit_nil_frac_part,
                           bool omit_trailing_frac_part_zeroes,
                           PronType pron_type);

// 3,005 -> {3, 0, 0, 0, 5}
absl::StatusOr<Digits> ParseArabicCardinal(absl::string_view input);

// 3万5 -> {3, 0, 0, 0, 5}
absl::StatusOr<Digits> ParseMixedKanjiCardinal(absl::string_view input);

template <typename ParseDigitFn>
absl::StatusOr<Digits> ParseDecimalFractionalPart(absl::string_view input,
                                                  ParseDigitFn parse_digit) {
  using ::subako_nlp::DecodeUtf8;
  using ::subako_nlp::UnsafeEncodeUtf8;

  Digits result;
  absl::string_view remaining_frac = input;
  while (!remaining_frac.empty()) {
    std::size_t code_point_len;
    const char32_t code_point = DecodeUtf8(remaining_frac, &code_point_len);
    remaining_frac.remove_prefix(code_point_len);

    const int digit = parse_digit(code_point);
    if (digit == -1) {
      return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
             << "Non-digit [" << UnsafeEncodeUtf8(code_point)
             << "] in fractional part";
    }
    result.push_back(digit);
  }
  return result;
}

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_JAPANESE_NUMBER_VERBALIZATION_H_
