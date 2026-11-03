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

#ifndef MECARI_SEMIOTIC_JAPANESE_RATIO_VERBALIZATION_H_
#define MECARI_SEMIOTIC_JAPANESE_RATIO_VERBALIZATION_H_

#include "absl/container/inlined_vector.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_number_factorization.h"
#include "mecari/semiotic/japanese_number_verbalization.h"

namespace mecari {

using RatioVerbalization =
    absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits * 2 + 1>;

// E.g. VerbalizeRatio("16", "9") => じゅー ろく たい きゅー
// Numerator and denominator must be Arabic cardinals.
absl::StatusOr<RatioVerbalization> VerbalizeRatio(absl::string_view numerator,
                                                  absl::string_view denominator,
                                                  PronType pron_type);

absl::StatusOr<RatioVerbalization> VerbalizeRatio(Digits numerator,
                                                  Digits denominator,
                                                  PronType pron_type);
}  // namespace mecari

#endif  // MECARI_SEMIOTIC_JAPANESE_RATIO_VERBALIZATION_H_
