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

#ifndef MECARI_PITCH_ACCENT_JAPANESE_ACCENT_STATE_H_
#define MECARI_PITCH_ACCENT_JAPANESE_ACCENT_STATE_H_

#include <cstddef>
#include <cstdint>
#include <string>

#include "absl/log/check.h"
#include "mecari/pitch_accent/japanese_accent_label.h"

namespace mecari {

// Represents the pitch accent state of a subnode.
//
// Unlike `JapaneseAccentLabel` (which only stores `phrase_start`, `type` and
// `low_onset`), `JapaneseAccentState` also tracks whether a down-pitch has
// already occurred in the current accent phrase so that the "at most one
// down-pitch per accent phrase" constraint can be enforced using only pairwise
// transitions between adjacent subnodes.
//
// A state can be one of:
// - A regular state (`is_regular()`): a `(phrase_start, type, low_onset)`
//   accent label for a subnode where no down-pitch has occurred earlier in the
//   same accent phrase. `low_onset` is the Keihan-type register (低起式); it is
//   always false for Tokyo-type accents.
// - `AfterDownPitch()` (`is_after_down_pitch()`): a state with
//   `phrase_start=false, type=0` for a subnode where a down-pitch (`type > 0`)
//   has already occurred earlier in the same accent phrase. It is distinct from
//   the regular `phrase_start=false, type=0` state both to prevent a second
//   down-pitch in the same phrase and to distinguish post-down-pitch (low)
//   continuations from pre-down-pitch (high) continuations during scoring. It
//   has no register (`low_onset()` is false).
// - `Null()` (`is_null()`): a sentinel state for subnodes without an accent
//   label (pauses, unknowns, empty prons).
//
// A state has two numberings:
// - `id()`: the state ID used in feature keys. High-onset (Tokyo) regular
//   states keep the original `(type << 1) | phrase_start` (0..63),
//   `AfterDownPitch()` is 64 and `Null()` is 255, so feature keys of
//   Tokyo-type models are unchanged. Low-onset regular states are
//   `0x80 | (type << 1) | phrase_start` (128..191).
// - `dense_index()`: the dense candidate index
//   `(type << 2) | (low_onset << 1) | phrase_start` (`EncodeAccentLabel()`),
//   i.e. the index into `AccentLabel::feature_vectors()`.
// The conversions between the two are `RegularId()` (to `id()`) and
// `dense_index()`/`FromDenseIndex()`. They are constexpr (and in this header)
// so that the edge weight cache tables of `JapaneseAccentFeatureExtractor` can
// be built at compile time and indexed by `dense_index()` on the hot path.
class JapaneseAccentState {
 public:
  // Maximum mora count of a subnode whose pitch accent state can be
  // represented (aligned with `LexicalAccentTypes::kMaxValue`).
  static constexpr size_t kMaxRepresentableMoraCount = 31;

  // Default-constructs the null sentinel state.
  constexpr JapaneseAccentState() = default;

  // Constructs a state from its feature-key ID (`id()`).
  constexpr explicit JapaneseAccentState(uint8_t id) : id_(id) {}

  // `is_after_down_pitch` is only meaningful for `phrase_start=false, type=0`;
  // such a state is `AfterDownPitch()` regardless of `low_onset`.
  JapaneseAccentState(bool phrase_start, int type,
                      bool is_after_down_pitch = false, bool low_onset = false);

  explicit JapaneseAccentState(JapaneseAccentLabel label,
                               bool is_after_down_pitch = false)
      : JapaneseAccentState(label.phrase_start, label.type, is_after_down_pitch,
                            label.low_onset) {}

  static constexpr JapaneseAccentState AfterDownPitch() {
    return JapaneseAccentState(kAfterDownPitchId);
  }

  static constexpr JapaneseAccentState Null() {
    return JapaneseAccentState(kNullId);
  }

  // Number of regular states (dense candidate indices, see `dense_index()`)
  // for a subnode with `mora_count` moras: `4 * (mora_count + 1)`.
  static constexpr size_t NumRegularStatesForMoraCount(size_t mora_count) {
    return static_cast<size_t>(
        ::mecari::NumRegularStatesForMoraCount(static_cast<int>(mora_count)));
  }

  // The state ID used in feature keys (see the class comment).
  constexpr uint8_t id() const { return id_; }

  // The dense candidate index `(type << 2) | (low_onset << 1) | phrase_start`
  // of a regular state. `AfterDownPitch()` maps to
  // `NumRegularStatesForMoraCount(kMaxRepresentableMoraCount)` (128), just past
  // all regular states, and `Null()` maps to 255.
  constexpr uint8_t dense_index() const {
    if (is_null()) return 0xFF;
    if (is_after_down_pitch()) {
      return static_cast<uint8_t>(
          NumRegularStatesForMoraCount(kMaxRepresentableMoraCount));
    }
    return EncodeAccentLabel(phrase_start(), type(), low_onset());
  }

  // The regular state whose dense candidate index is `dense_index` (the
  // inverse of `dense_index()` for regular states).
  static constexpr JapaneseAccentState FromDenseIndex(uint8_t dense_index) {
    return JapaneseAccentState(RegularId(DecodeAccentPhraseStart(dense_index),
                                         DecodeAccentDownPitch(dense_index),
                                         DecodeAccentLowOnset(dense_index)));
  }

  constexpr bool is_null() const { return id_ == kNullId; }

  constexpr bool is_after_down_pitch() const {
    return id_ == kAfterDownPitchId;
  }

  constexpr bool is_regular() const {
    return !is_null() && !is_after_down_pitch();
  }

  constexpr bool phrase_start() const {
    return is_regular() && (id_ & kPhraseStartIdBit) != 0;
  }

  constexpr uint8_t type() const {
    return is_regular() ? static_cast<uint8_t>((id_ & ~kLowOnsetIdBit) >> 1)
                        : 0;
  }

  // Keihan-type register (低起式). Always false for `AfterDownPitch()` and
  // `Null()`.
  constexpr bool low_onset() const {
    return is_regular() && (id_ & kLowOnsetIdBit) != 0;
  }

  // Returns true if a down-pitch has occurred in the current accent phrase at
  // or before this state (either this state itself has `type() > 0`, or this
  // state is `AfterDownPitch()`).
  constexpr bool has_down_pitch_in_phrase() const {
    return type() > 0 || is_after_down_pitch();
  }

  // Returns true if transitioning from `*this` to `next` is a valid pitch
  // accent state transition.
  constexpr bool CanTransitionTo(JapaneseAccentState next) const {
    if (next.phrase_start()) return true;
    if (has_down_pitch_in_phrase()) return next.is_after_down_pitch();
    // Before the down-pitch, the register (高起/低起) is a property of the
    // accent phrase and must be carried over to the continuation subnode.
    return !next.is_after_down_pitch() && next.low_onset() == low_onset();
  }

  // Formats a human-readable debug description ("null", "after", "^0", "1",
  // "^L2", etc.).
  std::string FormatDescription() const;

  friend constexpr bool operator==(JapaneseAccentState a,
                                   JapaneseAccentState b) {
    return a.id_ == b.id_;
  }
  friend constexpr bool operator!=(JapaneseAccentState a,
                                   JapaneseAccentState b) {
    return a.id_ != b.id_;
  }
  friend constexpr bool operator<(JapaneseAccentState a,
                                  JapaneseAccentState b) {
    return a.id_ < b.id_;
  }

 private:
  // Bits of a regular state's ID: `type` is in bits 1..5.
  static constexpr uint8_t kPhraseStartIdBit = 0x01;
  static constexpr uint8_t kLowOnsetIdBit = 0x80;

  // Two special states exist outside the regular ranges ([0, 63] for high
  // onset, [128, 191] for low onset):
  // - `kAfterDownPitchId` (64): a subnode with `(phrase_start=false, type=0)`
  //   that follows a down-pitch (`type > 0`) earlier in the same accent phrase.
  // - `kNullId` (0xFF): sentinel state used for subnodes without an accent
  //   label (pauses, unknowns, empty prons).
  // Both values are part of the feature keys of existing models and must not
  // change.
  static constexpr uint8_t kAfterDownPitchId =
      2 * (kMaxRepresentableMoraCount + 1);
  static constexpr uint8_t kNullId = 0xFF;
  static_assert(kAfterDownPitchId == 64);

  // The feature-key ID of a regular state. High onset keeps the Tokyo-type ID
  // `(type << 1) | phrase_start`.
  static constexpr uint8_t RegularId(bool phrase_start, int type,
                                     bool low_onset) {
    return static_cast<uint8_t>((low_onset ? kLowOnsetIdBit : 0) | (type << 1) |
                                (phrase_start ? kPhraseStartIdBit : 0));
  }

  uint8_t id_ = kNullId;
};

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_JAPANESE_ACCENT_STATE_H_
