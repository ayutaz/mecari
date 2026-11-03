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

#include "mecari/pitch_accent/japanese_allowed_accent_labels.h"

#include "absl/strings/match.h"
#include "absl/strings/string_view.h"
#include "mecari/japanese_util.h"
#include "mecari/pitch_accent/japanese_accent_state.h"
#include "mecari/special_prons.h"

namespace mecari {

namespace {

bool IsSilPron(absl::string_view pron) {
  // `kUnkPron` is not a pause but we convert it to one in the TTS pipeline,
  // so treat it as a pause here.
  return absl::StartsWith(pron, kAnySil) || pron == kUnkPron;
}

bool IsPhraseStartAllowedForNonSilPrevPron(absl::string_view pron,
                                           absl::string_view prev_pron) {
  return !japanese_util::StartsWithHiraganaYoon(pron) ||
         absl::EndsWith(prev_pron, "ん");
}

}  // namespace

bool ShouldConsiderPitchAccent(absl::string_view subnode_pron) {
  if (absl::StartsWith(subnode_pron, kAnySil) || subnode_pron == kUnkPron ||
      subnode_pron == kEmptyPron) {
    return false;
  }

  // `JapaneseAccentState` cannot represent extremely long pronunciations, so we
  // skip accent prediction for them.
  //
  // One source of such abnormally long pronunciations is very long Latin
  // script words that have been transliterated into Japanese.
  constexpr int kUtf8MoraByteSize = 3;
  return subnode_pron.size() <=
         JapaneseAccentState::kMaxRepresentableMoraCount * kUtf8MoraByteSize;
}

bool IsPossibleDownPitchMora(absl::string_view mora) {
  return !(mora == "っ" || mora == "ー" || mora == "ん");
}

bool IsPhraseStartAllowed(absl::string_view pron, absl::string_view prev_pron) {
  // These are the conditions under which the TTS pipeline will attach a yoon
  // to the previous pron, making a boundary here unrepresentable.
  return IsSilPron(prev_pron) ||
         IsPhraseStartAllowedForNonSilPrevPron(pron, prev_pron);
}

JapaneseAccentPhraseBeginRule JapaneseAccentPhraseBeginRuleIterator::Advance(
    absl::string_view pron) {
  if (pron == kEmptyPron) return JapaneseAccentPhraseBeginRule::kForbidden;

  const absl::string_view prev_pron = prev_pron_;
  prev_pron_ = pron;

  const bool is_prev_sil = is_prev_sil_;
  is_prev_sil_ = IsSilPron(pron);

  if (is_prev_sil) return JapaneseAccentPhraseBeginRule::kRequired;
  if (!prev_pron.empty() &&
      !IsPhraseStartAllowedForNonSilPrevPron(pron, prev_pron))
    return JapaneseAccentPhraseBeginRule::kForbidden;
  return JapaneseAccentPhraseBeginRule::kAny;
}

}  // namespace mecari
