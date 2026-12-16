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

#ifndef MECARI_CORPUS_FIX_JA_SENTENCE_ACCENTS_H_
#define MECARI_CORPUS_FIX_JA_SENTENCE_ACCENTS_H_

#include "mecari/corpus.pb.h"
#include "mecari/pitch_accent/japanese_accent_label.h"

namespace mecari {

// Detects and fixes out-of-bounds accents types.
void FixOutOfBoundsAccents(AnnotatedSentence* sentence);

// Shifts accents on ん, ー, and っ to the left (Tokyo-type). Keihan-type
// accents may put the down-pitch on these moras, so they are kept as is.
void FixAccentsOnInvalidMora(AnnotatedSentence* sentence,
                             AccentSystem accent_system = AccentSystem::kTokyo);

// Ensures begin_group after silences and no accent on special prons.
// Also detects and fixes out-of-bounds accents types.
void FixupAccents(AnnotatedSentence* sentence);

}  // namespace mecari

#endif  // MECARI_CORPUS_FIX_JA_SENTENCE_ACCENTS_H_
