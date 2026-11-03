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

#ifndef MECARI_PITCH_ACCENT_JAPANESE_ALLOWED_ACCENT_LABELS_H_
#define MECARI_PITCH_ACCENT_JAPANESE_ALLOWED_ACCENT_LABELS_H_

#include "absl/strings/string_view.h"

namespace mecari {

// Whether this subnode can have any type of accent.
// Accents are disallowed on sils, empty prons, and unknown prons.
bool ShouldConsiderPitchAccent(absl::string_view subnode_pron);

// Whether down-pitch can fall on this mora.
// Returns false for っ, ー, and ん.
bool IsPossibleDownPitchMora(absl::string_view mora);

// Whether this pronunciation can be a phrase start.
// We disallow phrase starts for prons starting with the little mora
// (ぁぃぅぇぉゃゅょゎ) or choon (ー)  when the yoon can be attached to the
// preceding pron.
bool IsPhraseStartAllowed(absl::string_view pron, absl::string_view prev_pron);

// Whether a pitch accent phrase must or must not begin here.
enum class JapaneseAccentPhraseBeginRule { kAny, kRequired, kForbidden };

// Decides whether a pitch accent is required or forbidden based on whether
// the previous subnode is a sil (or we're at the start).
class JapaneseAccentPhraseBeginRuleIterator {
 public:
  // Returns true if the given subnode pron must begin an accent phrase (^).
  JapaneseAccentPhraseBeginRule Advance(absl::string_view pron);

 private:
  absl::string_view prev_pron_;
  bool is_prev_sil_ = true;
};

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_JAPANESE_ALLOWED_ACCENT_LABELS_H_
