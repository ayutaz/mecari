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

// A uniform interface for loading and storing
// JapaneseAnalyzerWithLinearNode(AndAccent)ScorerData.
#ifndef MECARI_JAPANESE_LINEAR_MODEL_MANIP_H_
#define MECARI_JAPANESE_LINEAR_MODEL_MANIP_H_

#include <cstdint>

#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "flatbuffers/flatbuffers.h"
#include "flatbuffers/vector.h"
#include "mecari/japanese_feature_extractor.lite.fbs.h"
#include "mecari/japanese_model_linear.lite.fbs.h"
#include "mecari/japanese_model_linear_pron_only.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.lite.fbs.h"

namespace mecari {

struct MecariModelData {
  const flatbuffers::Vector<uint8_t>* lattice_populator = nullptr;
  const flatbuffers::Vector<uint8_t>* node_scorer = nullptr;
  const JapaneseFeatureExtractorData* node_scorer_root = nullptr;
  const flatbuffers::Vector<uint8_t>* accent_scorer = nullptr;
  const JapaneseAccentFeatureExtractorData* accent_scorer_root = nullptr;
};

struct MecariModelOffsets {
  flatbuffers::Offset<flatbuffers::Vector<std::uint8_t>> lattice_populator;
  flatbuffers::Offset<flatbuffers::Vector<std::uint8_t>> node_scorer;
  flatbuffers::Offset<flatbuffers::Vector<std::uint8_t>> accent_scorer;
};

absl::StatusOr<MecariModelData> LoadMecariModelData(absl::string_view buffer);
void CreateAndFinishMecariModelData(flatbuffers::FlatBufferBuilder& fbb,
                                    MecariModelOffsets offsets);

}  // namespace mecari

#endif  // MECARI_JAPANESE_LINEAR_MODEL_MANIP_H_
