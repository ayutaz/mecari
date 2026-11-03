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

#include "mecari/japanese_lattice_populator_resources_loader.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/escaping.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "mecari/japanese_lattice_populator.lite.fbs.h"
#include "mecari/japanese_lattice_populator_resources.h"
#include "mecari/japanese_model_base.lite.fbs.h"
#include "mecari/japanese_model_linear.lite.fbs.h"
#include "mecari/japanese_model_linear_pron_only.lite.fbs.h"
#include "mecari/mecab_mozc/japanese_model_mecab.lite.fbs.h"

namespace mecari {

namespace {

absl::StatusOr<const JapaneseLatticePopulatorData*>
LoadJapaneseLatticePopulatorDataFromModelData(
    absl::Span<const std::uint8_t> data) {
  if (data.size() < 4)
    return absl::InvalidArgumentError("Data buffer too small");
  const absl::string_view id(
      flatbuffers::GetBufferIdentifier(data.data()),
      flatbuffers::FlatBufferBuilder::kFileIdentifierLength);
  if (id == JapaneseAnalyzerMecabDataIdentifier()) {
    return GetJapaneseAnalyzerMecabData(data.data())
        ->lattice_populator_nested_root();
  } else if (id ==
             JapaneseAnalyzerWithLinearNodeAndAccentScorerDataIdentifier()) {
    return GetJapaneseAnalyzerWithLinearNodeAndAccentScorerData(data.data())
        ->lattice_populator_nested_root();
  } else if (id == JapaneseAnalyzerWithLinearNodeScorerDataIdentifier()) {
    return GetJapaneseAnalyzerWithLinearNodeScorerData(data.data())
        ->lattice_populator_nested_root();
  } else if (id == JapaneseAnalyzerBaseDataIdentifier()) {
    return GetJapaneseAnalyzerBaseData(data.data())
        ->lattice_populator_nested_root();
  }
  return absl::InvalidArgumentError(
      absl::StrCat("Unknown model identifier: ", absl::CHexEscape(id)));
}

absl::StatusOr<const JapaneseLatticePopulatorData*>
LoadJapaneseLatticePopulatorDataFromModelData(absl::string_view data) {
  return LoadJapaneseLatticePopulatorDataFromModelData(absl::MakeSpan(
      reinterpret_cast<const std::uint8_t*>(data.data()), data.size()));
}

}  // namespace

// Maps the lattice populator resources from any model type
// defined in `japanese_model_*.fbs`. The result will not own the data.
absl::StatusOr<OwnedJapaneseLatticePopulatorResources>
LoadJapaneseLatticePopulatorResourcesFromModelData(
    absl::Span<const std::uint8_t> data) {
  ABSL_ASSIGN_OR_RETURN(const auto populator_data,
                        LoadJapaneseLatticePopulatorDataFromModelData(data));
  return OwnedJapaneseLatticePopulatorResources::Build(populator_data);
}

// Maps the lattice populator resources from any model type
// defined in `japanese_model_*.fbs`. The result will own the data.
absl::StatusOr<OwnedJapaneseLatticePopulatorResources>
LoadJapaneseLatticePopulatorResourcesFromModelData(
    std::unique_ptr<std::string> data) {
  ABSL_ASSIGN_OR_RETURN(const auto populator_data,
                        LoadJapaneseLatticePopulatorDataFromModelData(*data));
  return OwnedJapaneseLatticePopulatorResources::Build(populator_data,
                                                       std::move(data));
}

}  // namespace mecari
