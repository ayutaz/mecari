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

#ifndef MECARI_PITCH_ACCENT_JAPANESE_CORPUS_PITCH_ACCENT_H_
#define MECARI_PITCH_ACCENT_JAPANESE_CORPUS_PITCH_ACCENT_H_

#include "google/protobuf/repeated_field.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "mecari/corpus.pb.h"

namespace mecari {

// Return true if at least one token is allowed to have accent annotation.
bool IsPronAccentAnnotationAllowed(const AnnotatedSentence& sentence);

// Return true if `pron_part` must have accent information.
// if pron is empty or unknown, no accent is required.
bool IsPronAccentAnnotationAllowed(const Token::PronPart& pron_part);

// Sets empty `accent` accent field on all pron parts that can have accent
// but do not have it.
void PopulateFlatAccentsInPronParts(
    google::protobuf::RepeatedPtrField<Token::PronPart>* pron_parts);

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_JAPANESE_CORPUS_PITCH_ACCENT_H_
