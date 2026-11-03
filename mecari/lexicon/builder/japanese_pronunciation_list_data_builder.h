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

#ifndef MECARI_LEXICON_BUILDER_JAPANESE_PRONUNCIATION_LIST_DATA_BUILDER_H_
#define MECARI_LEXICON_BUILDER_JAPANESE_PRONUNCIATION_LIST_DATA_BUILDER_H_

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "absl/container/inlined_vector.h"
#include "absl/status/statusor.h"
#include "absl/types/span.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "flatbuffers/flatbuffers.h"
#include "gloop/util/gtl/unique_array.h"
#include "mecari/corpus.pb.h"
#include "mecari/lexicon/japanese_pronunciation_list_data.lite.fbs.h"
#include "subako_nlp/hamlex/builder/trie_builder.h"

namespace mecari {

class JapanesePronunciationListDataBuilderResult {
 public:
  absl::StatusOr<flatbuffers::Offset<JapanesePronunciationListDataFb>>
  ToFlatBuffer(flatbuffers::FlatBufferBuilder& fbb) const;

  size_t unique_size() const { return trie_data_.unique_size(); }

 private:
  JapanesePronunciationListDataBuilderResult(
      subako_nlp::hamlex::TrieBuilderResult&& trie_data,
      gtl::UniqueArray<uint64_t> spelling_to_trie_index, size_t num_spellings)
      : trie_data_(std::move(trie_data)),
        spelling_to_trie_index_(std::move(spelling_to_trie_index)),
        num_spellings_(num_spellings) {}

  subako_nlp::hamlex::TrieBuilderResult trie_data_;
  gtl::UniqueArray<uint64_t> spelling_to_trie_index_;
  size_t num_spellings_;

  friend class JapanesePronunciationListDataBuilder;
};

class JapanesePronunciationListDataBuilder {
 public:
  explicit JapanesePronunciationListDataBuilder(
      const subako_nlp::hamlex::TrieBuilderResult* spellings_trie_result)
      : spellings_trie_result_(spellings_trie_result) {}

  // Adds a list of entries with the same spelling.
  // Entries must outlive the builder.
  void Add(absl::Span<const mecari::Token* const> entries);

  absl::StatusOr<JapanesePronunciationListDataBuilderResult> Build() &&;

 private:
  const subako_nlp::hamlex::TrieBuilderResult* spellings_trie_result_;
  std::vector<absl::InlinedVector<const mecari::Token*, 1>> entry_lists_;
};

}  // namespace mecari

#endif  // MECARI_LEXICON_BUILDER_JAPANESE_PRONUNCIATION_LIST_DATA_BUILDER_H_
