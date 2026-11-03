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

#ifndef MECARI_SEMIOTIC_JAPANESE_ASCII_VERBALIZATION_H_
#define MECARI_SEMIOTIC_JAPANESE_ASCII_VERBALIZATION_H_

#include <optional>

#include "absl/container/inlined_vector.h"
#include "absl/strings/string_view.h"
#include "mecari/japanese_pron_and_lex_accent.h"

namespace mecari {

constexpr PronAndLexAccent kPlusPron = {"ぷらす", 0, "プラス"};
constexpr PronAndLexAccent kMinusPron = {"まいなす", 0, "マイナス"};

std::optional<PronAndLexAccent> VerbalizeAsciiLetter(char c);

absl::InlinedVector<PronAndLexAccent, 6> VerbalizeAsciiLetters(
    absl::string_view str);

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_JAPANESE_ASCII_VERBALIZATION_H_
