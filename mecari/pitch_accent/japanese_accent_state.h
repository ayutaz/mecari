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
// Unlike `JapaneseAccentLabel` (which only stores `phrase_start` and `type`),
// `JapaneseAccentState` also tracks whether a down-pitch has already occurred
// in the current accent phrase so that the "at most one down-pitch per accent
// phrase" constraint can be enforced using only pairwise transitions between
// adjacent subnodes.
//
// A state can be one of:
// - A regular state (`is_regular()`): a `(phrase_start, type)` accent label for
//   a subnode where no down-pitch has occurred earlier in the same accent
//   phrase.
// - `AfterDownPitch()` (`is_after_down_pitch()`): a state with
//   `phrase_start=false, type=0` for a subnode where a down-pitch (`type > 0`)
//   has already occurred earlier in the same accent phrase. It is distinct from
//   the regular `phrase_start=false, type=0` state both to prevent a second
//   down-pitch in the same phrase and to distinguish post-down-pitch (low)
//   continuations from pre-down-pitch (high) continuations during scoring.
// - `Null()` (`is_null()`): a sentinel state for subnodes without an accent
//   label (pauses, unknowns, empty prons).
class JapaneseAccentState {
 public:
  // Maximum mora count of a subnode whose pitch accent state can be
  // represented (aligned with `LexicalAccentTypes::kMaxValue`).
  static constexpr size_t kMaxRepresentableMoraCount = 31;

  // Default-constructs the null sentinel state.
  constexpr JapaneseAccentState() = default;

  constexpr explicit JapaneseAccentState(uint8_t id) : id_(id) {}

  constexpr JapaneseAccentState(bool phrase_start, uint8_t type,
                                bool is_after_down_pitch = false)
      : id_((!phrase_start && type == 0 && is_after_down_pitch)
                ? kAfterDownPitchId
                : EncodeAccentLabel(phrase_start, type)) {
    DCHECK_LE(type, kMaxRepresentableMoraCount);
  }

  constexpr explicit JapaneseAccentState(JapaneseAccentLabel label,
                                         bool is_after_down_pitch = false)
      : JapaneseAccentState(label.phrase_start, label.type,
                            is_after_down_pitch) {}

  static constexpr JapaneseAccentState AfterDownPitch() {
    return JapaneseAccentState(kAfterDownPitchId);
  }

  static constexpr JapaneseAccentState Null() {
    return JapaneseAccentState(kNullId);
  }

  // For a subnode with `mora_count` moras, regular state IDs are encoded as
  // `(down_pitch << 1) | phrase_start` for `down_pitch` in [0, mora_count],
  // yielding `2 * (mora_count + 1)` regular states in [0, 2 * mora_count + 1].
  static constexpr size_t NumRegularStatesForMoraCount(size_t mora_count) {
    return 2 * (mora_count + 1);
  }

  constexpr uint8_t id() const { return id_; }

  constexpr bool is_null() const { return id_ == kNullId; }

  constexpr bool is_after_down_pitch() const {
    return id_ == kAfterDownPitchId;
  }

  constexpr bool is_regular() const {
    return !is_null() && !is_after_down_pitch();
  }

  constexpr bool phrase_start() const {
    return is_regular() && DecodeAccentPhraseStart(id_);
  }

  constexpr uint8_t type() const {
    return is_regular() ? DecodeAccentDownPitch(id_) : 0;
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
    return has_down_pitch_in_phrase() ? next.is_after_down_pitch()
                                      : !next.is_after_down_pitch();
  }

  // Formats a human-readable debug description ("null", "after", "^0", "1",
  // etc.).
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
  static constexpr uint8_t kAfterDownPitchId =
      2 * (kMaxRepresentableMoraCount + 1);
  static constexpr uint8_t kNullId = 0xFF;

  // Regular states encode `(down_pitch << 1) | phrase_start` in
  // `[0, kAfterDownPitchId - 1]`. Two special states exist outside the regular
  // range:
  // - `kAfterDownPitchId`: a subnode with `(phrase_start=false, type=0)`
  //   that follows a down-pitch (`type > 0`) earlier in the same accent phrase.
  // - `kNullId` (0xFF): sentinel state used for subnodes without an accent
  //   label (pauses, unknowns, empty prons).
  uint8_t id_ = kNullId;
};

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_JAPANESE_ACCENT_STATE_H_
