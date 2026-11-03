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

#include "mecari/ltsv.h"

#include <string>

#include "absl/algorithm/container.h"
#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"

namespace mecari::io {
namespace {
void EncodeKV(absl::string_view key, absl::string_view value,
              std::string* output) {
  if (!output->empty()) output->append("\t");
  output->append(key.data(), key.size());
  output->append(":");
  output->append(value.data(), value.size());
}
}  // namespace

absl::Status FromLTSVLine(absl::string_view line, LTSV& ltsv) {
  ltsv.clear();
  ltsv.reserve(absl::c_count(line, '\t') + 1);
  for (absl::string_view token : absl::StrSplit(line, '\t')) {
    if (token.empty())
      return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
             << "LTSV field is empty: [" << line << "]";
    const auto pos = token.find(':');
    if (absl::string_view::npos == pos)
      return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
             << "LTSV field does not contain a ':': [" << line << "]";
    const absl::string_view key(token.substr(0, pos));
    const absl::string_view value(token.substr(pos + 1));
    for (const auto& [k, v] : ltsv) {
      if (k == key) {
        return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
               << "Duplicate LTSV field [" << key << "] in [" << line << "]";
      }
    }
    ltsv.emplace_back(key, value);
  }
  return absl::OkStatus();
}

absl::StatusOr<LTSV> FromLTSVLine(absl::string_view line) {
  LTSV ltsv;
  ABSL_RETURN_IF_ERROR(FromLTSVLine(line, ltsv));
  return ltsv;
}

}  // namespace mecari::io
