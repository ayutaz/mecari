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

#ifndef MECARI_FOREIGN_SCRIPT_ROMAJI_TO_HIRAGANA_PRON_H_
#define MECARI_FOREIGN_SCRIPT_ROMAJI_TO_HIRAGANA_PRON_H_

#include <optional>
#include <string>

#include "absl/strings/string_view.h"

namespace mecari {

enum class DoubleVowelElongation {
  kFinalAndInitialOnly,
  kAll,
  kNone,
};

struct RomajiToHiraganaPronOptions {
  // How to handle ASCII double vowels (aa, uu, ii, ee, oo) elongation.
  DoubleVowelElongation double_vowel_elongation =
      DoubleVowelElongation::kFinalAndInitialOnly;

  // If true, allows geminating 'r' (e.g. "perri" -> "ぺっり").
  bool allow_r_gemination = false;

  // If true, supports "zwi" -> "ずぃ" conversion.
  bool support_zwi = false;

  // If true, supports 'x' followed by a vowel to produce a small vowel.
  bool support_x_small_vowels = false;

  // If false, "oh" is never treated as "おー".
  bool support_oh_elongation = true;
};

// Produces Hiragana pronunciation of the given Romaji.
//
// Supported romaji formats:
//
// * Hepburn
//   https://en.wikipedia.org/wiki/Hepburn_romanization
//
// * Nihon-shiki
//   https://en.wikipedia.org/wiki/Nihon-shiki_romanization
//
// * Kunrei-shiki
//   https://en.wikipedia.org/wiki/Kunrei-shiki_romanization
//
//
// * Wāpuro rōmaji: partial support (see below).
//   https://en.wikipedia.org/wiki/W%C4%81puro_r%C5%8Dmaji
//
//   Supported:
//
//   * `jy[auo]` → じ[ゃゅょ].
//   * `l` is treated the same as `r`.
//
//   Supported but may be removed in the future:
//
//   * `v[aiueo]` → ゔ[ぁぃぇぉ].
//   * `cy[aiueo]` → ち[ゃぃゅぇょ]
//   * `(t|d)h[aiueo]` → (て|で)[ゃぃゅぇょ]
//   * `(t|d)w[aiueo]` → (と|ど)[ぁぃぅぇぉ]
//   * `(qw?|kw|gw)[aiueo]` → (く|ぐ)[ぁぃぅぇぉ]
//   * `qy[aiueo]` → (く|ぐ)[ぁぃぅぇぉ]
//
//   Intentionally **unsupported**:
//
//   * The usage of `l` to indicate small kana, such as `teli` → てぃ,
//     `ltu` → っ.
//     Similar usage of `x` is only supported when `support_x_small_vowels` is
//     true.
//
//   * `nn` → ん
//
// Requires:
//   Input characters with circumflex (Â) or macron (Ō) must be NFC-normalized.
//
// Outputs:
//
// * Uses modern transcription of we/wi → うぇ/うぃ (instead of ゑ/ゐ).
//
// * Preserves the Nihon-shiki Yotsugana distinction.
//   https://en.wikipedia.org/wiki/Yotsugana
std::optional<std::string> RomajiToHiraganaPron(
    absl::string_view input, RomajiToHiraganaPronOptions options = {});

}  // namespace mecari

#endif  // MECARI_FOREIGN_SCRIPT_ROMAJI_TO_HIRAGANA_PRON_H_
