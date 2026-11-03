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

#ifndef MECARI_LTSV_H_
#define MECARI_LTSV_H_

#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"

namespace mecari::io {

// LTSV: named TSV format, allows to encode key/value pairs without
// any schema.
// Example:  key1:value1<tab>key2:value2<tab>...

using LTSV = std::vector<std::pair<absl::string_view, absl::string_view>>;

// Parse TSV line.
absl::Status FromLTSVLine(absl::string_view line, LTSV& ltsv);

absl::StatusOr<LTSV> FromLTSVLine(absl::string_view line);

}  // namespace mecari::io
#endif  // MECARI_LTSV_H_
