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

#ifndef MECARI_JAPANESE_ANALYZER_LINEAR_RESOURCES_H_
#define MECARI_JAPANESE_ANALYZER_LINEAR_RESOURCES_H_

#include <memory>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/escaping.h"
#include "absl/strings/str_cat.h"
#include "flatbuffers/flatbuffers.h"
#include "mecari/japanese_feature_extractor.h"
#include "mecari/japanese_lattice_populator_resources.h"
#include "mecari/japanese_model_linear.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.h"

namespace mecari {

// Owns the JapaneseAnalyzerLinear resources, and, optionally, the backing
// buffer.
struct OwnedJapaneseAnalyzerLinearResources {
  static absl::StatusOr<OwnedJapaneseAnalyzerLinearResources> BuildFromRoot(
      std::unique_ptr<std::string> data_buf) {
    if (data_buf->size() < 4)
      return absl::InvalidArgumentError("buffer too small");
    const auto* data = data_buf->data();
    ABSL_RETURN_IF_ERROR(CheckIdentifier(data));
    return Build(GetJapaneseAnalyzerWithLinearNodeAndAccentScorerData(data),
                 std::move(data_buf));
  }

  static absl::StatusOr<OwnedJapaneseAnalyzerLinearResources> BuildFromRoot(
      const void* buffer) {
    ABSL_RETURN_IF_ERROR(CheckIdentifier(buffer));
    return Build(GetJapaneseAnalyzerWithLinearNodeAndAccentScorerData(buffer));
  }

  static absl::StatusOr<OwnedJapaneseAnalyzerLinearResources> Build(
      const JapaneseAnalyzerWithLinearNodeAndAccentScorerData* data,
      std::unique_ptr<std::string> data_buf = {}) {
    ABSL_ASSIGN_OR_RETURN(auto lattice_populator_resources,
                          OwnedJapaneseLatticePopulatorResources::Build(
                              data->lattice_populator_nested_root()));
    JapaneseFeatureExtractor feature_extractor(data->node_scorer_nested_root());
    ABSL_RETURN_IF_ERROR(feature_extractor.status());
    JapaneseAccentFeatureExtractor accent_feature_extractor(
        data->accent_scorer_nested_root(),
        lattice_populator_resources.AsResources().suffix_word_verbalizer);
    ABSL_RETURN_IF_ERROR(accent_feature_extractor.status());
    return OwnedJapaneseAnalyzerLinearResources{
        std::move(data_buf), std::move(lattice_populator_resources),
        std::move(feature_extractor), std::move(accent_feature_extractor)};
  }

  static absl::Status CheckIdentifier(const void* buffer) {
    const char* expected =
        JapaneseAnalyzerWithLinearNodeAndAccentScorerDataIdentifier();
    const absl::string_view actual = absl::string_view(
        flatbuffers::GetBufferIdentifier(buffer),
        flatbuffers::FlatBufferBuilder::kFileIdentifierLength);
    if (actual != expected) {
      return absl::InvalidArgumentError(absl::StrCat(
          "Invalid identifier for "
          "JapaneseAnalyzerWithLinearNodeAndAccentScorerData: expected ",
          expected, ", got ", absl::CHexEscape(actual)));
    }
    return absl::OkStatus();
  }

  std::unique_ptr<std::string> data_buf;

  OwnedJapaneseLatticePopulatorResources lattice_populator_resources;
  JapaneseFeatureExtractor feature_extractor;
  JapaneseAccentFeatureExtractor accent_feature_extractor;
};

}  // namespace mecari

#endif  // MECARI_JAPANESE_ANALYZER_LINEAR_RESOURCES_H_
