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

#ifndef MECARI_LEXICON_BUILDER_JAPANESE_LEXICON_NORMALIZER_H_
#define MECARI_LEXICON_BUILDER_JAPANESE_LEXICON_NORMALIZER_H_

#include "absl/functional/function_ref.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"

namespace mecari {

inline bool JapaneseLexiconSurfaceNoFilter(absl::string_view surface) {
  return true;
}

// Options for `NormalizeJapaneseLexicon`.
struct NormalizeJapaneseLexiconOptions {
  // If true, `reading_parts` is used instead of `pron_parts` to populate
  // the pronunciations.
  bool use_reading_instead_of_pron = false;

  // If true, `pos`, `lid`, `rid`, and `cost` are removed.
  bool remove_mecab_info = false;

  //  Only spellings for which the filter returns true are included.
  absl::FunctionRef<bool(absl::string_view surface)> filter =
      &JapaneseLexiconSurfaceNoFilter;
};

// Normalizes the given Japanese lexicon in several ways:
//
// 1. Merges entries that only differ by `lex_accent_types` and/or `tags` by
//    merging `lex_accent_types` and `tags` with order-preserving deduplication.
// 2. If a surface has entries with the "*" pronunciation (indicating an unknown
//    pronunciation), and also entries with a valid pronunciation, removes the
//    entries with the "*" pronunciation.
// 3. For the entries with the "*" pronunciation, clears the pronunciation.
// 4. Removes the `reading_parts` field. If this field is present and
//    `use_reading_instead_of_pron` is true, replaces `pron_parts` with it.
// 5. Orders entries by spelling, then in a stable order.
absl::StatusOr<mecari::TextDictionary> NormalizeJapaneseLexicon(
    const mecari::TextDictionary& input,
    const NormalizeJapaneseLexiconOptions& options = {});

}  // namespace mecari

#endif  // MECARI_LEXICON_BUILDER_JAPANESE_LEXICON_NORMALIZER_H_
