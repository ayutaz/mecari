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

#ifndef MECARI_SEMIOTIC_JAPANESE_BASE_PREFIXED_DIGITS_VERBALIZATION_H_
#define MECARI_SEMIOTIC_JAPANESE_BASE_PREFIXED_DIGITS_VERBALIZATION_H_

#include <cstdint>

#include "absl/container/inlined_vector.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_number_verbalization.h"

namespace mecari {

constexpr uint8_t kMaxBasePrefixedWords = 10;

// 0110 => に しんすう ぜろ いち いち ぜろ
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxBasePrefixedWords>>
VerbalizeBasePrefixedBinaryDigits(DigitsSpan digits, PronType pron_type);

// 1237 => はっ しんすう いち にー さん なな
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxBasePrefixedWords>>
VerbalizeBasePrefixedOctalDigits(DigitsSpan digits, PronType pron_type);

// 0A1F => じゅうろく しんすう ぜろ えー いち えふ
absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxBasePrefixedWords>>
VerbalizeBasePrefixedHexadecimalDigits(absl::string_view digits,
                                       PronType pron_type);

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_JAPANESE_BASE_PREFIXED_DIGITS_VERBALIZATION_H_
