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

#include "mecari/corpus_format_flag.h"

#include "absl/log/check.h"
#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/statusor.h"
#include "absl/strings/match.h"
#include "absl/strings/string_view.h"
#include "gloop/util/gtl/value_or_die.h"

namespace mecari {

absl::StatusOr<CorpusFormat> CorpusFormatFromFlag(absl::string_view format) {
  if (format == "mcorpus") return CorpusFormat::MCORPUS;
  if (format == "ltsv") return CorpusFormat::LTSV;
  return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
         << "Invalid format: " << format;
}

absl::StatusOr<CorpusFormat> CorpusFormatFromFlags(absl::string_view flag_name,
                                                   absl::string_view path,
                                                   absl::string_view format) {
  if (format == "detect") {
    if (absl::EndsWith(path, ".mcorpus")) return CorpusFormat::MCORPUS;
    if (absl::EndsWith(path, ".ltsv") || absl::EndsWith(path, ".ltsv.xz"))
      return CorpusFormat::LTSV;
    return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
           << "Failed to infer format from --" << flag_name << ", pass --"
           << flag_name << "_format explicitly";
  }
  if (format == "mcorpus") return CorpusFormat::MCORPUS;
  if (format == "ltsv") return CorpusFormat::LTSV;
  return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
         << "Invalid --" << flag_name << "_format";
}

CorpusFormat GetCorpusFormatFromFlagsOrDie(absl::string_view flag_name,
                                           absl::string_view path,
                                           absl::string_view format) {
  const auto result = CorpusFormatFromFlags(flag_name, path, format);
  QCHECK_OK(result.status());
  return gtl::ValueOrDie(result);
}

}  // namespace mecari
