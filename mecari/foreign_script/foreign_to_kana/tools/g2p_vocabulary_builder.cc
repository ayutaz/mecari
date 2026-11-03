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

#include "mecari/foreign_script/foreign_to_kana/tools/g2p_vocabulary_builder.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "mecari/foreign_script/foreign_to_kana/vocabulary/g2p_vocabulary.lite.fbs.h"
#include "subako_nlp/hamlex/builder/list_offsets_builder.h"
#include "subako_nlp/hamlex/builder/trie_builder.h"
#include "subako_nlp/hamlex/trie.h"
#include "subako_nlp/int_encoding/int_encode.h"

namespace mecari::foreign_to_kana::tools {

absl::StatusOr<flatbuffers::Offset<G2PVocabularyFb>> BuildG2PVocabularyFb(
    flatbuffers::FlatBufferBuilder& fbb,
    const absl::flat_hash_map<
        std::string, absl::flat_hash_set<std::pair<std::string, float>>>&
        vocab) {
  std::vector<absl::string_view> sorted_keys;
  sorted_keys.reserve(vocab.size());
  for (const auto& [token, _] : vocab) {
    sorted_keys.push_back(token);
  }
  absl::c_sort(sorted_keys);

  subako_nlp::hamlex::TrieBuilder trie_builder;
  for (const absl::string_view key : sorted_keys) {
    trie_builder.Add(key);
  }
  auto trie_result = std::move(trie_builder).Build();

  // Collect unique Romaji strings.
  absl::flat_hash_set<std::string> unique_romaji;
  for (const auto& [_, entries] : vocab) {
    for (const auto& [value, _] : entries) {
      unique_romaji.insert(value);
    }
  }
  std::vector<std::string> sorted_romaji(unique_romaji.begin(),
                                         unique_romaji.end());
  absl::c_sort(sorted_romaji);
  absl::flat_hash_map<std::string, uint32_t> romaji_to_id;
  for (uint32_t id = 0; id < sorted_romaji.size(); ++id) {
    romaji_to_id[sorted_romaji[id]] = id;
  }

  std::string encoded_data;
  std::vector<uint64_t> offsets(trie_result.size() + 1);

  subako_nlp::hamlex::Trie trie(trie_result.data());
  for (uint32_t id = 0; id < trie.size(); ++id) {
    offsets[id] = encoded_data.size();
    const std::string key = trie[id];
    const auto it = vocab.find(key);
    if (it == vocab.end()) {
      return absl::InternalError(absl::StrCat("Key not found in vocab: ", key));
    }
    std::vector<std::pair<std::string, float>> sorted_entries(
        it->second.begin(), it->second.end());
    absl::c_sort(sorted_entries);
    for (const auto& [value, probability] : sorted_entries) {
      if (probability <= 0.0001) {
        LOG(INFO) << "Low probability entry: " << key << "|" << value << " ("
                  << probability << ")";
      }
      const uint32_t r_id = romaji_to_id[value];
      subako_nlp::EncodeVarint32(&encoded_data, r_id);
    }
  }
  offsets[trie_result.size()] = encoded_data.size();

  auto trie_offset = trie_result.ToFlatBuffer(fbb);
  auto data_offset =
      fbb.CreateVector(reinterpret_cast<const uint8_t*>(encoded_data.data()),
                       encoded_data.size());

  auto offsets_result = subako_nlp::hamlex::BuildListOffsets(offsets);
  auto offsets_offset = offsets_result.ToFlatBuffer(fbb);

  auto romaji_table_offset = fbb.CreateVectorOfStrings(sorted_romaji);

  return CreateG2PVocabularyFb(fbb, trie_offset, data_offset, offsets_offset,
                               romaji_table_offset);
}

}  // namespace mecari::foreign_to_kana::tools
