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

#ifndef MECARI_MECAB_MOZC_JAPANESE_ANALYZER_MECAB_RESOURCES_H_
#define MECARI_MECAB_MOZC_JAPANESE_ANALYZER_MECAB_RESOURCES_H_

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/escaping.h"
#include "absl/strings/str_cat.h"
#include "flatbuffers/flatbuffers.h"
#include "mecari/japanese_lattice_populator_resources.h"
#include "mecari/mecab_mozc/japanese_model_mecab.lite.fbs.h"
#include "mecari/mecab_mozc/transition_matrix.h"

namespace mecari {

// Owns the JapaneseAnalyzerMecab resources, and, optionally, the backing
// buffer.
struct OwnedJapaneseAnalyzerMecabResources {
  static absl::StatusOr<OwnedJapaneseAnalyzerMecabResources> Build(
      std::unique_ptr<std::string> data_buf) {
    if (data_buf->size() < 4)
      return absl::InvalidArgumentError("buffer too small");
    const std::uint8_t* raw_data =
        reinterpret_cast<const std::uint8_t*>(data_buf->data());
    if (!JapaneseAnalyzerMecabDataBufferHasIdentifier(raw_data)) {
      return absl::InvalidArgumentError(absl::StrCat(
          "Invalid identifier for JapaneseAnalyzerMecabData: ",
          absl::CHexEscape(flatbuffers::GetBufferIdentifier(raw_data))));
    }
    return Build(GetJapaneseAnalyzerMecabData(raw_data), std::move(data_buf));
  }

  static absl::StatusOr<OwnedJapaneseAnalyzerMecabResources> Build(
      const JapaneseAnalyzerMecabData* data,
      std::unique_ptr<std::string> data_buf = {}) {
    ABSL_ASSIGN_OR_RETURN(auto lattice_populator_resources,
                          OwnedJapaneseLatticePopulatorResources::Build(
                              data->lattice_populator_nested_root()));
    TransitionMatrix transition_matrix(data->transition_matrix_nested_root());
    ABSL_RETURN_IF_ERROR(transition_matrix.status());
    return OwnedJapaneseAnalyzerMecabResources{
        std::move(data_buf), std::move(lattice_populator_resources),
        std::move(transition_matrix)};
  }

  std::unique_ptr<std::string> data_buf;

  OwnedJapaneseLatticePopulatorResources lattice_populator_resources;

  TransitionMatrix transition_matrix;
};

}  // namespace mecari

#endif  // MECARI_MECAB_MOZC_JAPANESE_ANALYZER_MECAB_RESOURCES_H_
