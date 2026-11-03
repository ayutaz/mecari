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

#ifndef MECARI_JAPANESE_ANALYZER_LINEAR_FILE_LOADER_H_
#define MECARI_JAPANESE_ANALYZER_LINEAR_FILE_LOADER_H_

#include <memory>
#include <string>
#include <utility>

#include "absl/log/check.h"
#include "absl/memory/memory.h"
#include "absl/status/status.h"
#include "absl/strings/escaping.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/flatbuffers.h"
#include "gloop/util/status/ret_check.h"
#include "mecari/filesystem.h"
#include "mecari/japanese_analyzer_linear.h"
#include "mecari/japanese_analyzer_linear_resources.h"
#include "mecari/japanese_lattice_mecari.h"

namespace mecari {

inline JapaneseAnalyzerLinear<JapaneseLatticeMecari> LoadJapaneseAnalyzerLinear(
    absl::string_view path) {
  auto buffer = std::make_unique<std::string>();
  CHECK_OK(filesystem::GetContents(path, buffer.get(),
                                   /*is_binary=*/true));
  return JapaneseAnalyzerLinear<JapaneseLatticeMecari>(
      OwnedJapaneseAnalyzerLinearResources::BuildFromRoot(std::move(buffer))
          .value());
}

}  // namespace mecari

#endif  // MECARI_JAPANESE_ANALYZER_LINEAR_FILE_LOADER_H_
