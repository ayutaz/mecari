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

#ifndef MECARI_LEXICON_BUILDER_JAPANESE_LEXICON_BUILDER_H_
#define MECARI_LEXICON_BUILDER_JAPANESE_LEXICON_BUILDER_H_

#include "absl/functional/function_ref.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "flatbuffers/flatbuffers.h"
#include "mecari/corpus.pb.h"
#include "mecari/lexicon/builder/compile_japanese_lexicon_stats.pb.h"
#include "mecari/lexicon/builder/japanese_lexicon_normalizer.h"
#include "mecari/lexicon/japanese_lexicon.h"
#include "mecari/lexicon/japanese_lexicon_data.lite.fbs.h"

namespace mecari {

// Builds a `HamlexJapaneseLexiconDataFb` from the given
// `mecari::TextDictionary`.
//
// Arguments:
// * `use_reading_instead_of_pron`: When true, `reading_parts` is used instead
//   of `pron_parts` to populate the pronunciations.
// * `populate_mecab_context_info`: When true, lid, rid and cost are populated.
//   `populate_mecab_context_info` is used only when making the model from
//   MeCab-unidic.
// * `filter`:  Only spellings for which the filter returns true are included.
absl::StatusOr<flatbuffers::Offset<HamlexJapaneseLexiconDataFb>>
CompileJapaneseLexicon(flatbuffers::FlatBufferBuilder& fbb,
                       const mecari::TextDictionary& text_dictionary,
                       bool use_reading_instead_of_pron = false,
                       bool populate_mecab_context_info = false,
                       absl::FunctionRef<bool(absl::string_view surface)>
                           filter = &JapaneseLexiconSurfaceNoFilter,
                       CompileJapaneseLexiconStats* stats = nullptr);

// Builds a `HamlexJapaneseLexicon` from a dictionary proto.
//
// See `CompileJapaneseLexicon`.
inline absl::StatusOr<HamlexJapaneseLexicon> BuildHamlexJapaneseLexicon(
    const mecari::TextDictionary& text_dictionary,
    bool use_reading_instead_of_pron = false,
    bool populate_mecab_context_info = false,
    absl::FunctionRef<bool(absl::string_view surface)> filter =
        &JapaneseLexiconSurfaceNoFilter) {
  flatbuffers::FlatBufferBuilder fbb;
  ABSL_ASSIGN_OR_RETURN(
      const flatbuffers::Offset<HamlexJapaneseLexiconDataFb> data,
      CompileJapaneseLexicon(fbb, text_dictionary, use_reading_instead_of_pron,
                             populate_mecab_context_info));
  fbb.Finish(data);
  return HamlexJapaneseLexicon::From(fbb.Release());
}

}  // namespace mecari

#endif  // MECARI_LEXICON_BUILDER_JAPANESE_LEXICON_BUILDER_H_
