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

#ifndef MECARI_LEXICON_DICTIONARY_PRUNE_H_
#define MECARI_LEXICON_DICTIONARY_PRUNE_H_

#include "absl/status/status.h"
#include "mecari/corpus.pb.h"

namespace mecari {

// Case-folds surface fields in `text_dictionary`.
//
// When the dictionary contains multiple surfaces for a word but no case-folded
// surface, adds case-folded entries derived from the capitalized surfaces (e.g.
// this is the case for "No" in UniDic -- there are surfaces for "No" and "NO"
// but not "no").
//
// For entries that contains code points from multiple scripts, only keeps the
// original case form in the dictionary. Such tokens would be split by the
// Analyzer before lookup if there is no exact case match, and thus would never
// match a different case form. It is also dangerous to case-fold such
// tokens, e.g. "kΩ" is kilo-ohms but "kω" is not.
absl::Status CaseFoldDictionary(TextDictionary* text_dictionary);

// Gets rid of unnecessary vocab entries from the original dictionary
//
// Scans the entries in the dictionary and removes prons for surfaces that
// appear in the training data with a non-* pron, but never this one.
absl::Status RemoveUnnecessaryVocab(const TrainingCorpus& training_corpus,
                                    TextDictionary* text_dictionary);

}  // namespace mecari

#endif  // MECARI_LEXICON_DICTIONARY_PRUNE_H_
