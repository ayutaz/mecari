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

#ifndef MECARI_COUNTER_SUFFIX_SUFFIX_WORD_MAP_BUILDER_H_
#define MECARI_COUNTER_SUFFIX_SUFFIX_WORD_MAP_BUILDER_H_

#include <string>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "absl/status/status.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "flatbuffers/flatbuffers.h"
#include "mecari/counter_suffix/suffix_word_map.lite.fbs.h"
#include "mecari/filesystem.h"
#include "mecari/pron_converter/pron_aligner_data.h"
#include "mecari/pron_type.h"

namespace mecari::counter_suffix {

class SuffixWordMapBuilder {
 public:
  explicit SuffixWordMapBuilder(
      PronType pron_type,
      const japanese_pron_aligner::PronAlignerData* pron_aligner_data = nullptr)
      : pron_type_(pron_type), pron_aligner_data_(pron_aligner_data) {}

  absl::Status LoadUniDic(absl::string_view filename, int max_size = 33);
  absl::Status LoadMozc(absl::string_view mozc_dictionary_dir);
  absl::Status LoadMozcForTenji(absl::string_view mozc_readings_dictionary_dir,
                                absl::string_view mozc_prons_dictionary_dir);
  absl::Status LoadManual(absl::string_view filename);

  flatbuffers::Offset<SuffixWordMapData> BuildFlatBuffer(
      flatbuffers::FlatBufferBuilder* fbb) const;
  absl::Status Print(filesystem::WritableFile* out) const;

  struct EntryInfo {
    std::string type;
    std::string canonical_pron;
    absl::string_view comment;
  };

  using Entries =
      absl::flat_hash_map<std::string,
                          absl::flat_hash_map<std::string, EntryInfo>>;

  void Add(absl::string_view surface, absl::string_view reading,
           absl::string_view type, absl::string_view canonical_pron,
           absl::string_view comment = "");

 private:
  absl::Status LoadUniDicEntry(absl::Span<const std::string> w);
  absl::Status LoadMozcEntry(
      absl::Span<const std::string> w,
      const absl::flat_hash_set<int>& counter_suffix_ids);

  PronType pron_type_;
  const japanese_pron_aligner::PronAlignerData* pron_aligner_data_;
  Entries entries_;
};

}  // namespace mecari::counter_suffix

#endif  // MECARI_COUNTER_SUFFIX_SUFFIX_WORD_MAP_BUILDER_H_
