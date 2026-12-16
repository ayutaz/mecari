// Copyright 2026 Google LLC.
// Modified 2026 by The Mecari Keihan fork contributors.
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

#ifndef MECARI_PITCH_ACCENT_JAPANESE_ACCENT_LABEL_H_
#define MECARI_PITCH_ACCENT_JAPANESE_ACCENT_LABEL_H_

#include <cstdint>
#include <optional>
#include <string>

#include "absl/strings/str_cat.h"

namespace mecari {

// The pitch accent system of a model (`JapaneseAccentFeatureExtractorConfig.
// accent_system`). A model config without the field is Tokyo-type.
// - `kTokyo`: Tokyo-type (東京式). No register; the down-pitch never falls on
//   ん, ー or っ.
// - `kKeihan`: Keihan-type (京阪式). Accent phrases have a register (高起式 /
//   低起式, `JapaneseAccentLabel::low_onset`), and the down-pitch may fall on
//   ん, ー and っ.
enum class AccentSystem { kTokyo = 0, kKeihan = 1 };

// Converts the stored config value. Unknown values are treated as Tokyo-type.
constexpr AccentSystem AccentSystemFromConfigValue(std::uint32_t value) {
  return value == static_cast<std::uint32_t>(AccentSystem::kKeihan)
             ? AccentSystem::kKeihan
             : AccentSystem::kTokyo;
}

// Pitch accent phrase start + mora index (+ Keihan-type register).
//
// `low_onset` is the register (式) of a Keihan-type (京阪式) accent phrase:
// `true` for low onset (低起式), `false` for high onset (高起式). Tokyo-type
// accents always have `low_onset == false`. Within an accent phrase the
// register is carried by every subnode up to (and including) the subnode with
// the down-pitch; after the down-pitch it is canonically `false`.
struct JapaneseAccentLabel {
  bool phrase_start;
  int type;
  bool low_onset = false;

  bool operator==(const JapaneseAccentLabel& other) const {
    return phrase_start == other.phrase_start && type == other.type &&
           low_onset == other.low_onset;
  }
};

// Appends e.g. "^2", ">0", "^L2" (low onset) to `out`.
inline void PrintAccentDebugString(std::string* out,
                                   JapaneseAccentLabel accent) {
  constexpr char kAccentBeginGroup = '^';
  constexpr char kAccentContinueGroup = '>';
  constexpr char kAccentLowOnset = 'L';
  *out += accent.phrase_start ? kAccentBeginGroup : kAccentContinueGroup;
  if (accent.low_onset) *out += kAccentLowOnset;
  absl::StrAppend(out, accent.type);
}

// Encodes accent information in a byte, the dense candidate index of an accent
// label: `(down_pitch_mora << 2) | (low_onset << 1) | phrase_start`.
//
// This is the index into `AccentLabel::feature_vectors()`, not the state ID
// used in feature keys (see `JapaneseAccentState::id()`).
constexpr std::uint8_t EncodeAccentLabel(bool phrase_start, int down_pitch_mora,
                                         bool low_onset = false) {
  return static_cast<std::uint8_t>((down_pitch_mora << 2) |
                                   (static_cast<int>(low_onset) << 1) |
                                   static_cast<int>(phrase_start));
}

// Requires non-null accent, index == encoded_accent - 1.
constexpr bool DecodeAccentPhraseStart(std::uint8_t index) {
  return static_cast<bool>(index & 1);
}

// Requires non-null accent, index == encoded_accent - 1.
constexpr bool DecodeAccentLowOnset(std::uint8_t index) {
  return static_cast<bool>((index >> 1) & 1);
}

// Requires non-null accent, index == encoded_accent - 1.
constexpr std::uint8_t DecodeAccentDownPitch(std::uint8_t index) {
  return static_cast<std::uint8_t>(index >> 2);
}

// Number of dense candidate indices (`EncodeAccentLabel()`) for a subnode with
// `mora_count` moras: `type` in [0, mora_count] x `low_onset` x
// `phrase_start`, i.e. `4 * (mora_count + 1)`.
constexpr int NumRegularStatesForMoraCount(int mora_count) {
  return 4 * (mora_count + 1);
}

// Decodes accent information from a byte.
inline JapaneseAccentLabel DecodeAccentLabel(std::uint8_t index) {
  return JapaneseAccentLabel{DecodeAccentPhraseStart(index),
                             DecodeAccentDownPitch(index),
                             DecodeAccentLowOnset(index)};
}

// Decodes optional accent information from a byte.
inline std::optional<JapaneseAccentLabel> DecodeOptionalAccentLabel(
    std::uint8_t encoded) {
  if (encoded == 0) return std::nullopt;
  return DecodeAccentLabel(encoded - 1);
}

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_JAPANESE_ACCENT_LABEL_H_
