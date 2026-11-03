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

#include "mecari/semiotic/japanese_base_prefixed_digits_verbalization.h"

#include <cstdint>

#include "absl/container/inlined_vector.h"
#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/escaping.h"
#include "absl/strings/string_view.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_ascii_verbalization.h"
#include "mecari/semiotic/japanese_number_verbalization.h"

namespace mecari {

constexpr PronAndLexAccent kBaseNamePrefix2 = {"に", 0, "二"};
constexpr PronAndLexAccent kBaseNamePrefix8 = {"はっ", 0, "八"};
constexpr PronAndLexAccent kBaseNamePrefix16 = {"じゅーろく", 0, "十六"};
constexpr PronAndLexAccent kBaseNamePrefix16Reading = {"じゅうろく", 0, "十六"};

// 進数
constexpr PronAndLexAccent kBaseNameSuffix = {"しんすー", 0, "進数"};
constexpr PronAndLexAccent kBaseNameSuffixReading = {"しんすう", 0, "進数"};

absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxBasePrefixedWords>>
VerbalizeBasePrefixedBinaryDigits(DigitsSpan digits, PronType pron_type) {
  if (digits.empty())
    return absl::InvalidArgumentError("digits must not be empty");
  absl::InlinedVector<PronAndLexAccent, kMaxBasePrefixedWords> result;
  result.reserve(digits.size() + 2);
  result.push_back(kBaseNamePrefix2);
  result.push_back(pron_type != PronType::kReadings ? kBaseNameSuffix
                                                    : kBaseNameSuffixReading);
  for (const uint_fast8_t digit : digits) {
    if (digit >= 2) {
      return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
             << "digits must be <= 2, got: " << static_cast<int>(digit);
    }
    result.push_back(GetNativeDigitPronLong(digit, pron_type));
  }
  return result;
}

absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxBasePrefixedWords>>
VerbalizeBasePrefixedOctalDigits(DigitsSpan digits, PronType pron_type) {
  if (digits.empty())
    return absl::InvalidArgumentError("digits must not be empty");
  absl::InlinedVector<PronAndLexAccent, kMaxBasePrefixedWords> result;
  result.reserve(digits.size() + 2);
  result.push_back(kBaseNamePrefix8);
  result.push_back(pron_type != PronType::kReadings ? kBaseNameSuffix
                                                    : kBaseNameSuffixReading);
  for (const uint_fast8_t digit : digits) {
    if (digit >= 8) {
      return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
             << "digits must be <= 8, got: " << static_cast<int>(digit);
    }
    result.push_back(GetNativeDigitPronLong(digit, pron_type));
  }
  return result;
}

absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxBasePrefixedWords>>
VerbalizeBasePrefixedHexadecimalDigits(absl::string_view digits,
                                       PronType pron_type) {
  if (digits.empty())
    return absl::InvalidArgumentError("digits must not be empty");
  absl::InlinedVector<PronAndLexAccent, kMaxBasePrefixedWords> result;
  result.reserve(digits.size() + 2);
  result.push_back(pron_type != PronType::kReadings ? kBaseNamePrefix16
                                                    : kBaseNamePrefix16Reading);
  result.push_back(pron_type != PronType::kReadings ? kBaseNameSuffix
                                                    : kBaseNameSuffixReading);
  for (const char digit : digits) {
    if (absl::ascii_isdigit(digit)) {
      result.push_back(GetNativeDigitPronLong(digit - '0', pron_type));
    } else if ((digit >= 'a' && digit <= 'f') ||
               (digit >= 'A' && digit <= 'F')) {
      result.push_back(VerbalizeAsciiLetter(digit).value());
    } else {
      return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
             << "digits must be in (0..9, a..f, A..F), got: '"
             << absl::CHexEscape(digits) << "'";
    }
  }
  return result;
}

}  // namespace mecari
