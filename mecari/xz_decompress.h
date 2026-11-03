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

#ifndef MECARI_XZ_DECOMPRESS_H_
#define MECARI_XZ_DECOMPRESS_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/strings/string_view.h"
#include "gloop/util/status/status.h"

namespace mecari {

absl::Status XzDecompress(absl::string_view compressed,
                          std::string* decompressed,
                          std::size_t buffer_size = 64 * 1024);

absl::Status XzDecompress(absl::string_view compressed,
                          std::vector<std::uint8_t>* decompressed,
                          std::size_t buffer_size = 64 * 1024);

}  // namespace mecari

#endif  // MECARI_XZ_DECOMPRESS_H_
