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

#include "mecari/japanese_lattice_populator_resources_file_loader.h"

#include <memory>
#include <string>
#include <utility>

#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/match.h"
#include "absl/strings/string_view.h"
#include "gloop/util/status/ret_check.h"
#include "mecari/filesystem.h"
#include "mecari/japanese_lattice_populator_resources.h"
#include "mecari/japanese_lattice_populator_resources_loader.h"
#include "mecari/xz_decompress.h"

namespace mecari {

absl::StatusOr<OwnedJapaneseLatticePopulatorResources>
LoadJapaneseLatticePopulatorResourcesFromModelFile(absl::string_view filename) {
  std::string buf;
  {
    ABSL_ASSIGN_OR_RETURN(auto input, filesystem::NewReadableFileAsStatusOr(
                                          filename, /*is_binary=*/true));
    RET_CHECK(input->ReadAll(&buf));
  }
  if (absl::EndsWith(filename, ".xz")) {
    std::string decompressed;
    ABSL_RETURN_IF_ERROR(XzDecompress(buf, &decompressed));
    buf = std::move(decompressed);
  }

  return LoadJapaneseLatticePopulatorResourcesFromModelData(
      std::make_unique<std::string>(std::move(buf)));
}

}  // namespace mecari
