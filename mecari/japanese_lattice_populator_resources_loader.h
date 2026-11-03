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

#ifndef MECARI_JAPANESE_LATTICE_POPULATOR_RESOURCES_LOADER_H_
#define MECARI_JAPANESE_LATTICE_POPULATOR_RESOURCES_LOADER_H_

#include <cstdint>
#include <memory>
#include <string>

#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/japanese_lattice_populator_resources.h"

namespace mecari {

// Maps the lattice populator resources from any model type
// defined in `japanese_model_*.fbs`. The result will not own the data.
absl::StatusOr<OwnedJapaneseLatticePopulatorResources>
LoadJapaneseLatticePopulatorResourcesFromModelData(
    absl::Span<const std::uint8_t> data);

inline absl::StatusOr<OwnedJapaneseLatticePopulatorResources>
LoadJapaneseLatticePopulatorResourcesFromModelData(absl::string_view data) {
  return LoadJapaneseLatticePopulatorResourcesFromModelData(absl::MakeSpan(
      reinterpret_cast<const std::uint8_t*>(data.data()), data.size()));
}

// Maps the lattice populator resources from any model type
// defined in `japanese_model_*.fbs`. The result will own the data.
absl::StatusOr<OwnedJapaneseLatticePopulatorResources>
LoadJapaneseLatticePopulatorResourcesFromModelData(
    std::unique_ptr<std::string> data);

}  // namespace mecari

#endif  // MECARI_JAPANESE_LATTICE_POPULATOR_RESOURCES_LOADER_H_
