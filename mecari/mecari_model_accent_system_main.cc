// Copyright 2026 The Mecari Keihan fork contributors.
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

// Prints the pitch accent system of a linear model file, read back from the
// accent feature extractor config embedded in the model:
//
//   accent_system=keihan (1)
//   accent_system=tokyo (0)    (also when the config has no such field)

#include <cstdint>
#include <iostream>
#include <string>

#include "absl/flags/flag.h"
#include "absl/log/check.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "flatbuffers/flatbuffers.h"
#include "gloop/base/init_google.h"
#include "mecari/filesystem.h"
#include "mecari/japanese_model_linear.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_label.h"

ABSL_FLAG(std::string, model, "", "Linear model file (MJLL).");

namespace mecari {
namespace {

absl::Status Run() {
  std::string buffer;
  ABSL_RETURN_IF_ERROR(filesystem::GetContents(absl::GetFlag(FLAGS_model),
                                               &buffer, /*is_binary=*/true));
  if (buffer.size() < 8 ||
      !JapaneseAnalyzerWithLinearNodeAndAccentScorerDataBufferHasIdentifier(
          buffer.data())) {
    return absl::InvalidArgumentError("Not a linear model (MJLL) file");
  }
  flatbuffers::Verifier verifier(
      reinterpret_cast<const uint8_t*>(buffer.data()), buffer.size());
  if (!VerifyJapaneseAnalyzerWithLinearNodeAndAccentScorerDataBuffer(
          verifier)) {
    return absl::InvalidArgumentError("Corrupt linear model file");
  }
  const auto* model =
      GetJapaneseAnalyzerWithLinearNodeAndAccentScorerData(buffer.data());
  const auto* accent_scorer = model->accent_scorer_nested_root();
  if (accent_scorer == nullptr) {
    return absl::NotFoundError("The model has no pitch accent scorer");
  }
  const auto* config = accent_scorer->config();
  // An absent config or field reads as 0: Tokyo-type (see
  // `AccentSystemFromConfigValue`).
  const uint32_t value = config == nullptr ? 0 : config->accent_system();
  const AccentSystem accent_system = AccentSystemFromConfigValue(value);
  std::cout << "accent_system="
            << (accent_system == AccentSystem::kKeihan ? "keihan" : "tokyo")
            << " (" << value << ")" << std::endl;
  return absl::OkStatus();
}

}  // namespace
}  // namespace mecari

int main(int argc, char* argv[]) {
  InitGoogle(argv[0], &argc, &argv, true);
  QCHECK_OK(mecari::Run());
  return 0;
}
