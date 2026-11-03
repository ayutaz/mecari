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

#ifndef MECARI_JAPANESE_PRON_AND_LEX_ACCENT_H_
#define MECARI_JAPANESE_PRON_AND_LEX_ACCENT_H_

#include <cstdint>
#include <iosfwd>
#include <ostream>

#include "absl/container/inlined_vector.h"
#include "absl/strings/string_view.h"

namespace mecari {

// A pronunciation with a single lexical accent.
struct PronAndLexAccent {
  // Hiragana pronunciation.
  absl::string_view pron;

  // Lexical accent, as the index after the down-pitch mora.
  // See `SplitIntoMoras`.
  std::uint8_t accent;

  // An optional spelling using (kanji and/or kana) for this pronunciation.
  // For example, for the word is "10" the spelling may be "十".
  absl::string_view spelling;

  static constexpr std::uint8_t kNoAccent = 0xff;

  bool has_accent() const { return accent != kNoAccent; }
};

std::ostream& operator<<(std::ostream& out,
                         const PronAndLexAccent& pron_and_accent);

struct PronAndLexAccents {
  // Hiragana pronunciation.
  absl::string_view pron;

  // Lexical accents. An accent is specified by the index after the down-pitch
  // mora. See `SplitIntoMoras`.
  absl::InlinedVector<std::uint8_t, 4> accents;

  // An optional spelling using (kanji and/or kana) for this pronunciation.
  // For example, for the word is "10" the spelling may be "十".
  absl::string_view spelling;
};

std::ostream& operator<<(std::ostream& out,
                         const PronAndLexAccents& pron_and_accents);

}  // namespace mecari

#endif  // MECARI_JAPANESE_PRON_AND_LEX_ACCENT_H_
