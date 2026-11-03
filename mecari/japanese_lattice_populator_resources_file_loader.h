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

#ifndef MECARI_JAPANESE_LATTICE_POPULATOR_RESOURCES_FILE_LOADER_H_
#define MECARI_JAPANESE_LATTICE_POPULATOR_RESOURCES_FILE_LOADER_H_

#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/japanese_lattice_populator_resources.h"

namespace mecari {

// Loads the lattice populator resources from any model type
// defined in `japanese_model_*.fbs`. Supports model files compressed with `xz`.
absl::StatusOr<OwnedJapaneseLatticePopulatorResources>
LoadJapaneseLatticePopulatorResourcesFromModelFile(absl::string_view filename);

}  // namespace mecari

#endif  // MECARI_JAPANESE_LATTICE_POPULATOR_RESOURCES_FILE_LOADER_H_
