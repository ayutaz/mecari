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

#ifndef MECARI_LEXICON_BUILDER_JAPANESE_DICTIONARY_PRUNE_H_
#define MECARI_LEXICON_BUILDER_JAPANESE_DICTIONARY_PRUNE_H_

#include "absl/status/status.h"
#include "mecari/corpus.pb.h"

namespace mecari {

// 1. Removes unnecessary vocabulary (see `RemoveUnnecessaryVocab`).
// 2. Extracts unambiguous all-caps LSEQ entries and normalizes all LSEQ
//    entries.
// 3. Case-folds the dictionary.
absl::Status DictionaryPrune(TextDictionary& text_dictionary,
                             TrainingCorpus& training_corpus,
                             TextDictionary& lseq_dictionary);

// Removes all entries that contain letters that are not kanji or kana.
absl::Status DictionaryPruneForTenji(TextDictionary& text_dictionary,
                                     TrainingCorpus& training_corpus,
                                     TrainingCorpus& test_corpus);

}  // namespace mecari

#endif  // MECARI_LEXICON_BUILDER_JAPANESE_DICTIONARY_PRUNE_H_
