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

#include "mecari/lexicon/japanese_lexicon_data.h"

#include <cstdint>
#include <optional>
#include <utility>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "mecari/lexicon/field_decoders/japanese_mecab_context_info_decoder.h"
#include "mecari/lexicon/japanese_lexicon_data.lite.fbs.h"
#include "mecari/lexicon/japanese_pronunciation_list_data.h"
#include "subako_nlp/hamlex/entry_list_trie.h"
#include "subako_nlp/hamlex/trie.h"

namespace mecari {

namespace hamlex = ::subako_nlp::hamlex;

absl::StatusOr<HamlexJapaneseLexiconData> HamlexJapaneseLexiconData::From(
    const HamlexJapaneseLexiconDataFb* data) {
  std::optional<JapanesePronunciationListData> pronunciations_opt;
  if (data->pronunciation_data() != nullptr) {
    ABSL_ASSIGN_OR_RETURN(
        JapanesePronunciationListData pronunciations,
        JapanesePronunciationListData::From(data->pronunciation_data()));
    pronunciations_opt.emplace(std::move(pronunciations));
  }
  hamlex::Trie entry_list_trie_keys{data->entry_list_trie()->trie_data()};
  ABSL_ASSIGN_OR_RETURN(auto entry_list_trie_values,
                        hamlex::EntryListMapValueDecoder<FieldsDecoder>::From(
                            *data->entry_list_trie(),
                            FieldsDecoder{JapaneseDictionaryTagMaskDecoder{},
                                          JapaneseMecabContextInfoDecoder{}}));
  return HamlexJapaneseLexiconData{
      hamlex::EntryListTrie<FieldsDecoder>{std::move(entry_list_trie_keys),
                                           std::move(entry_list_trie_values)},
      std::move(pronunciations_opt)};
}

absl::StatusOr<HamlexJapaneseLexiconData> HamlexJapaneseLexiconData::From(
    absl::string_view data) {
  if (data.empty()) return absl::InvalidArgumentError("buffer is empty");
  const std::uint8_t* raw_data =
      reinterpret_cast<const std::uint8_t*>(data.data());
  return From(flatbuffers::GetRoot<HamlexJapaneseLexiconDataFb>(raw_data));
}

}  // namespace mecari
