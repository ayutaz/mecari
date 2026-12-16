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

#ifndef MECARI_PITCH_ACCENT_JAPANESE_CORPUS_PITCH_ACCENT_H_
#define MECARI_PITCH_ACCENT_JAPANESE_CORPUS_PITCH_ACCENT_H_

#include "absl/status/status.h"
#include "google/protobuf/repeated_field.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "mecari/corpus.pb.h"
#include "mecari/pitch_accent/japanese_accent_label.h"

namespace mecari {

// Return true if at least one token is allowed to have accent annotation.
bool IsPronAccentAnnotationAllowed(const AnnotatedSentence& sentence);

// Return true if `pron_part` must have accent information.
// if pron is empty or unknown, no accent is required.
bool IsPronAccentAnnotationAllowed(const Token::PronPart& pron_part);

// Propagates the Keihan-type register (`Accent.low_onset`) of each phrase
// start to the following continuation parts of the same accent phrase, up to
// and including the part that holds the down-pitch (type > 0). Parts after the
// down-pitch get `low_onset = false` (canonical form: after the down-pitch the
// pitch is low whatever the register). Parts without an accent are skipped.
// Sentences without `^L` (Tokyo-type) are unchanged.
void PropagateAccentRegister(AnnotatedSentence* sentence);

// Returns InvalidArgument if `sentence` has a low-onset (`^L`) part but the
// model being trained is Tokyo-type, which has no low-onset labels.
absl::Status ValidateAccentRegister(const AnnotatedSentence& sentence,
                                    AccentSystem accent_system);

// Sets empty `accent` accent field on all pron parts that can have accent
// but do not have it.
void PopulateFlatAccentsInPronParts(
    google::protobuf::RepeatedPtrField<Token::PronPart>* pron_parts);

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_JAPANESE_CORPUS_PITCH_ACCENT_H_
