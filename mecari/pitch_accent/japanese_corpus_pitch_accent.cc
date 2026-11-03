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

#include "mecari/pitch_accent/japanese_corpus_pitch_accent.h"

#include "absl/strings/match.h"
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

void PopulateFlatAccentsInPronParts(
    google::protobuf::RepeatedPtrField<Token::PronPart>* pron_parts) {
  for (auto& pron_part : *pron_parts)
    if (!absl::StartsWith(pron_part.pron(), kAnySil) &&
        pron_part.pron() != kUnkPron && pron_part.pron() != kEmptyPron)
      pron_part.mutable_accent();  // Creates the `accent` field.
}

}  // namespace mecari
