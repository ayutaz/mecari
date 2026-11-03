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

#include "mecari/japanese_linear_model_manip.h"

#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "mecari/japanese_model_linear.lite.fbs.h"
#include "mecari/japanese_model_linear_pron_only.lite.fbs.h"

namespace mecari {

absl::StatusOr<MecariModelData> LoadMecariModelData(absl::string_view buffer) {
  if (buffer.size() < 4)
    return absl::InvalidArgumentError("Data buffer too small");
  const char* const data = buffer.data();
  const absl::string_view id(
      flatbuffers::GetBufferIdentifier(data),
      flatbuffers::FlatBufferBuilder::kFileIdentifierLength);
  if (id == JapaneseAnalyzerWithLinearNodeScorerDataIdentifier()) {
    const auto* fb = GetJapaneseAnalyzerWithLinearNodeScorerData(data);
    return MecariModelData{
        .lattice_populator = fb->lattice_populator(),
        .node_scorer = fb->node_scorer(),
        .node_scorer_root = fb->node_scorer_nested_root(),
    };
  } else if (id ==
             JapaneseAnalyzerWithLinearNodeAndAccentScorerDataIdentifier()) {
    const auto* fb = GetJapaneseAnalyzerWithLinearNodeAndAccentScorerData(data);
    return MecariModelData{
        .lattice_populator = fb->lattice_populator(),
        .node_scorer = fb->node_scorer(),
        .node_scorer_root = fb->node_scorer_nested_root(),
        .accent_scorer = fb->accent_scorer(),
        .accent_scorer_root = fb->accent_scorer_nested_root(),
    };
  } else {
    return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
           << "Not a linear model identifier: " << id;
  }
}

void CreateAndFinishMecariModelData(flatbuffers::FlatBufferBuilder& fbb,
                                    MecariModelOffsets offsets) {
  if (offsets.accent_scorer.IsNull()) {
    FinishJapaneseAnalyzerWithLinearNodeScorerDataBuffer(
        fbb, CreateJapaneseAnalyzerWithLinearNodeScorerData(
                 fbb, offsets.lattice_populator, offsets.node_scorer));
  } else {
    FinishJapaneseAnalyzerWithLinearNodeAndAccentScorerDataBuffer(
        fbb, CreateJapaneseAnalyzerWithLinearNodeAndAccentScorerData(
                 fbb, offsets.lattice_populator, offsets.node_scorer,
                 offsets.accent_scorer));
  }
}

}  // namespace mecari
