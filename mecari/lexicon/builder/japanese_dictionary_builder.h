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

#ifndef MECARI_LEXICON_BUILDER_JAPANESE_DICTIONARY_BUILDER_H_
#define MECARI_LEXICON_BUILDER_JAPANESE_DICTIONARY_BUILDER_H_

#include <cstdint>
#include <initializer_list>
#include <string>

#include "absl/functional/function_ref.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "flatbuffers/flatbuffers.h"
#include "mecari/corpus.pb.h"
#include "mecari/lexicon/builder/compile_japanese_lexicon_stats.pb.h"
#include "mecari/lexicon/builder/japanese_lexicon_normalizer.h"
#include "mecari/lexicon/japanese_lexicon_data.lite.fbs.h"

namespace mecari {

class JapaneseDictionaryBuilder {
 public:
  // static utility function to compile `text_dictionary` into
  // `dictionary_data`
  // When `populate_mecab_context_info` is true, lid, rid and cost are
  // populated. `populate_mecab_context_info` is used only when making the model
  // from MeCab-unidic.
  static absl::StatusOr<flatbuffers::Offset<HamlexJapaneseLexiconDataFb>> Build(
      const TextDictionary& text_dictionary,
      flatbuffers::FlatBufferBuilder* fbb,
      bool populate_mecab_context_info = false,
      CompileJapaneseLexiconStats* stats = nullptr);

  explicit JapaneseDictionaryBuilder(bool populate_mecab_context_info = false);

  // Adds one token to the dictionary.
  absl::Status Add(const Token& token);

  // Adds `surface` and `pron` to the dictionary.
  absl::Status Add(absl::string_view surface, absl::string_view pron,
                   std::initializer_list<std::uint8_t> accent_type = {});
  absl::Status AddWithTags(absl::string_view surface, absl::string_view pron,
                           std::initializer_list<Token::DictionaryTag> tags);

  // Serializes the dictionary
  absl::StatusOr<flatbuffers::Offset<HamlexJapaneseLexiconDataFb>> Build(
      flatbuffers::FlatBufferBuilder* fbb,
      absl::FunctionRef<bool(absl::string_view surface)> filter =
          &JapaneseLexiconSurfaceNoFilter,
      CompileJapaneseLexiconStats* stats = nullptr) const;

 private:
  const bool populate_mecab_context_info_ = false;
  TextDictionary text_dictionary_;
};

}  // namespace mecari
#endif  // MECARI_LEXICON_BUILDER_JAPANESE_DICTIONARY_BUILDER_H_
