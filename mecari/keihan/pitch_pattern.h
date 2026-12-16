// Copyright 2026 The Mecari Keihan fork contributors.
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

// Per-mora high/low (H/L) pitch of Keihan-type accent phrases, for TTS.
//
// The rise of a low-onset phrase is not distinctive in Keihan-type accent, so
// its place is set by a rule (see docs/keihan/pitch-pattern.md), based on the
// literature and the same display rules as the review page (`phrase_pitch` in
// tools/keihan/py/src/keihan_tools/eval_sentences.py). No human has verified
// it.

#ifndef MECARI_KEIHAN_PITCH_PATTERN_H_
#define MECARI_KEIHAN_PITCH_PATTERN_H_

#include <string>
#include <vector>

#include "absl/status/statusor.h"
#include "absl/types/span.h"

namespace mecari {

// Returns the H/L string of one accent phrase of `mora_count` moras with the
// register `low_onset` and the nucleus `type` (the mora just before the fall,
// 1-based; 0 = no nucleus). A `type` larger than `mora_count` is read as
// `mora_count`.
//
//   High onset: H up to the nucleus mora, then L; all H without a nucleus.
//   Low onset:  H only on the nucleus mora, L before and after it. Without a
//               nucleus, H only on the last mora; a 1-mora phrase is "L".
//
// A fall within a mora (e.g. 雨 L2 said alone) is shown as H on the nucleus
// mora. Returns "" for invalid input: `mora_count` < 1, `type` < 0, or a
// low-onset phrase with the nucleus on its first mora (L1 does not exist).
std::string KeihanPitchPattern(int mora_count, bool low_onset, int type);

// One pron part of a sentence, in order.
struct KeihanPitchPart {
  int mora_count = 0;
  // Parts without an accent (e.g. pauses) take no part in phrases.
  bool has_accent = false;
  bool phrase_start = false;
  // Read on the phrase start only (continuation parts follow it).
  bool low_onset = false;
  // The nucleus within this part (0 = none).
  int type = 0;
};

// The Keihan-type fields of one pron part.
struct KeihanPartPitch {
  // The register of the phrase the part is in.
  bool low_onset = false;
  // H/L for each mora of the part; "" for parts without an accent.
  std::string pitch;
};

// Groups `parts` into accent phrases (a phrase starts at a part with
// `phrase_start`, or at the first accented part), computes each phrase's
// `KeihanPitchPattern` and splits it back over the parts. The nucleus of a
// phrase is the first nucleus in it. Particles and other continuation parts
// are part of the phrase. Returns an error for a phrase that has no pattern
// (a low-onset phrase whose first nucleus is on its first mora).
absl::StatusOr<std::vector<KeihanPartPitch>> KeihanPhrasePitches(
    absl::Span<const KeihanPitchPart> parts);

}  // namespace mecari

#endif  // MECARI_KEIHAN_PITCH_PATTERN_H_
