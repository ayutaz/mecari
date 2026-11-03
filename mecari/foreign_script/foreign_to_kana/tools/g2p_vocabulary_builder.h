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

#ifndef MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_TOOLS_G2P_VOCABULARY_BUILDER_H_
#define MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_TOOLS_G2P_VOCABULARY_BUILDER_H_

#include <string>
#include <utility>

#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "absl/status/statusor.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "mecari/foreign_script/foreign_to_kana/vocabulary/g2p_vocabulary.lite.fbs.h"

namespace mecari::foreign_to_kana::tools {

absl::StatusOr<flatbuffers::Offset<G2PVocabularyFb>> BuildG2PVocabularyFb(
    flatbuffers::FlatBufferBuilder& fbb,
    const absl::flat_hash_map<
        std::string, absl::flat_hash_set<std::pair<std::string, float>>>&
        vocab);

}  // namespace mecari::foreign_to_kana::tools

#endif  // MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_TOOLS_G2P_VOCABULARY_BUILDER_H_
