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

#ifndef MECARI_LEXICON_JAPANESE_PRONUNCIATION_CODEBOOK_H_
#define MECARI_LEXICON_JAPANESE_PRONUNCIATION_CODEBOOK_H_

#include <cstdint>
#include <string>

#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"

namespace mecari {

// Japanese pronunciations are inherently moraic, so we use a moraic
// representation internally instead of a SAMPA-based syllabic representation.
//
// A Japanese pronunciation is encoded as a sequence of parts, each one
// corresponding to a potential pitch accent phrase.
//
// Each part is one of:
//
// 1. Empty pron: "∅".
// 2. A pause: "sil-s", "sil-m", or "sil-l".
// 3. A sequence of Hiragana up to U+3096 and Chōonpu ("ー", representing vowel
//    elongation).

// These codes are used directly, they do not correspond to any symbols.
constexpr uint8_t kJapanesePronunciationEntrySeparator = 1;
constexpr uint8_t kJapanesePronunciationPartSeparator = 2;
constexpr uint8_t kJapanesePronunciationSpellingSeparator = 3;

// These codes are part of the API to allow the client to use them directly
// without decoding.
constexpr uint8_t kJapanesePronunciationEmptyPronCode = 4;
constexpr uint8_t kJapanesePronunciationSilShortCode = 5;
constexpr uint8_t kJapanesePronunciationSilMediumCode = 6;
constexpr uint8_t kJapanesePronunciationSilLongCode = 7;

// The total number of symbols that may be decoded directly.
// 0 is unused (so that MARISA_TEXT_TAIL option can be used in the trie).
// 1 is the entry separator.
// 2 is the pron part separator.
// 3 is the spelling separator.
// 4 is the empty pronunciation.
// 5..7 are silences of different length.
constexpr uint8_t kJapanesePronunciationNumSpecialCodes = 8;

// The maximum code value.
// In a stream of bytes, any bytes larger than this value can be used
// for other purposes (e.g. for encoding a set of lexical pitch accent
// positions).
constexpr uint8_t kJapanesePronunciationMaxCode = 94;

// Consumes the first pronunciation symbol and return its code.
absl::StatusOr<uint8_t> ToJapanesePronunciationSymbolCode(
    absl::string_view& input);

// Returns the symbol corresponding to the given code.
absl::StatusOr<std::string> FromJapanesePronunciationSymbolCode(uint8_t code);

}  // namespace mecari

#endif  // MECARI_LEXICON_JAPANESE_PRONUNCIATION_CODEBOOK_H_
