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

#include "mecari/pitch_accent/japanese_corpus_pitch_accent.h"

#include "absl/status/status.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "mecari/corpus.pb.h"
#include "mecari/special_prons.h"

namespace mecari {

bool IsPronAccentAnnotationAllowed(const AnnotatedSentence& sentence) {
  for (const auto& token : sentence.tokens())
    for (const auto& pron_part : token.pron_parts())
      if (pron_part.has_accent() && IsPronAccentAnnotationAllowed(pron_part))
        return true;
  return false;
}

bool IsPronAccentAnnotationAllowed(const Token::PronPart& pron_part) {
  return (!absl::StartsWith(pron_part.pron(), kAnySil) &&
          pron_part.pron() != kUnkPron && pron_part.pron() != kEmptyPron);
}

void PropagateAccentRegister(AnnotatedSentence* sentence) {
  // The register of the current phrase, until its down-pitch.
  bool low_onset = false;
  for (auto& token : *sentence->mutable_tokens()) {
    for (auto& part : *token.mutable_pron_parts()) {
      if (!part.has_accent()) continue;
      auto& accent = *part.mutable_accent();
      if (accent.begin_group()) {
        low_onset = accent.low_onset();
      } else if (accent.low_onset() != low_onset) {
        accent.set_low_onset(low_onset);
      }
      // After the down-pitch the pitch is low whatever the register.
      if (accent.type() > 0) low_onset = false;
    }
  }
}

absl::Status ValidateAccentRegister(const AnnotatedSentence& sentence,
                                    AccentSystem accent_system) {
  if (accent_system == AccentSystem::kKeihan) return absl::OkStatus();
  for (const auto& token : sentence.tokens()) {
    for (const auto& part : token.pron_parts()) {
      if (part.has_accent() && part.accent().low_onset()) {
        return absl::InvalidArgumentError(
            absl::StrCat("Low-onset (^L) accent in \"", token.surface(),
                         "\" cannot be trained into a Tokyo-type model; use "
                         "--ja_accent_system=keihan"));
      }
    }
  }
  return absl::OkStatus();
}

void PopulateFlatAccentsInPronParts(
    google::protobuf::RepeatedPtrField<Token::PronPart>* pron_parts) {
  for (auto& pron_part : *pron_parts)
    if (!absl::StartsWith(pron_part.pron(), kAnySil) &&
        pron_part.pron() != kUnkPron && pron_part.pron() != kEmptyPron)
      pron_part.mutable_accent();  // Creates the `accent` field.
}

}  // namespace mecari
