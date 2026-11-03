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

#include "mecari/semiotic/japanese_ascii_verbalization.h"

#include <array>
#include <optional>

#include "absl/container/inlined_vector.h"
#include "absl/strings/ascii.h"
#include "absl/strings/string_view.h"
#include "mecari/japanese_pron_and_lex_accent.h"

namespace mecari {

namespace {
static const std::array<PronAndLexAccent, 26> kAsciiLetters = {{
    {"えー", 1, "A"},   {"びー", 1, "B"},       {"しー", 1, "C"},
    {"でぃー", 1, "D"}, {"いー", 1, "E"},       {"えふ", 1, "F"},
    {"じー", 1, "G"},   {"えいち", 1, "H"},     {"あい", 1, "I"},
    {"じぇー", 1, "J"}, {"けー", 1, "K"},       {"える", 1, "L"},
    {"えむ", 1, "M"},   {"えぬ", 1, "N"},       {"おー", 1, "O"},
    {"ぴー", 1, "P"},   {"きゅー", 1, "Q"},     {"あーる", 1, "R"},
    {"えす", 1, "S"},   {"てぃー", 1, "T"},     {"ゆー", 1, "U"},
    {"ぶい", 1, "V"},   {"だぶりゅー", 1, "W"}, {"えっくす", 1, "X"},
    {"わい", 1, "Y"},   {"ぜっと", 1, "Z"},
}};

}  // namespace

std::optional<PronAndLexAccent> VerbalizeAsciiLetter(char c) {
  c = absl::ascii_toupper(static_cast<unsigned char>(c));
  if (c < 'A' || c > 'Z') return std::nullopt;
  return kAsciiLetters[static_cast<unsigned char>(c - 'A')];
}

absl::InlinedVector<PronAndLexAccent, 6> VerbalizeAsciiLetters(
    absl::string_view str) {
  absl::InlinedVector<PronAndLexAccent, 6> result;
  for (const char c : str) {
    const auto pron = VerbalizeAsciiLetter(c);
    if (pron.has_value()) result.push_back(*pron);
  }
  if (result.size() == 1) result[0].spelling = {};
  return result;
}

}  // namespace mecari
