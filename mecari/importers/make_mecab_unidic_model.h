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

#ifndef MECARI_IMPORTERS_MAKE_MECAB_UNIDIC_MODEL_H_
#define MECARI_IMPORTERS_MAKE_MECAB_UNIDIC_MODEL_H_

#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "mecari/pron_converter/pron_aligner_data.h"
#include "mecari/pron_type.h"

namespace mecari {

struct MakeMecabUnidicModelResult {
  flatbuffers::FlatBufferBuilder dictionary;
  flatbuffers::FlatBufferBuilder transition_matrix;
};

absl::StatusOr<MakeMecabUnidicModelResult> MakeMecabUnidicModel(
    absl::string_view unidic_dir, PronType pron_type,
    absl::string_view dictionary_paths,
    const japanese_pron_aligner::PronAlignerData* pron_aligner_data = nullptr);

}  // namespace mecari

#endif  // MECARI_IMPORTERS_MAKE_MECAB_UNIDIC_MODEL_H_
