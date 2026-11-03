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

#ifndef MECARI_MCORPUS_CST_PARSE_H_
#define MECARI_MCORPUS_CST_PARSE_H_

#include <cstddef>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "absl/base/attributes.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/mcorpus/cst.h"

namespace mcorpus {

// Parses a corpus into a `Cst`.
absl::StatusOr<Cst> ParseCorpusToCst(absl::string_view input);

// Same as above. If there are errors, the contents of `cst` are undefined.
absl::Status ParseCorpusToCst(absl::string_view input, Cst* result);

// Parses a line into a `Cst::Line`.
absl::StatusOr<Cst::Line> ParseLineToCst(absl::string_view input);

// Same as above. If there are errors, the contents of `result` are undefined.
absl::Status ParseLineToCst(absl::string_view input, Cst::Line* result);

// Structured mcorpus parse error.
struct ParseError {
  static constexpr std::size_t kNoLineNum = 0;

  std::size_t line_num;  // line number, 1-based (`kNoLineNum` indicates null)

  // code point index within the line, 1-based.
  std::size_t line_code_point_pos;

  // byte index within the line, 1-based.
  std::size_t line_byte_pos;

  std::string message;

  explicit operator std::string() const;
  explicit operator absl::Status() const;
};

// Parses the corpus and collects errors.
// If there are errors, the contents of `result` are undefined.
[[nodiscard]] std::vector<ParseError> ParseCorpusToCstOrErrors(
    absl::string_view input, Cst* result);

// Parses a line into a `Cst::Line`
// If there are errors, the contents of `cst` are undefined.
[[nodiscard]] std::optional<ParseError> ParseLineToCstOrError(
    absl::string_view input, Cst::Line* result);

}  // namespace mcorpus

#endif  // MECARI_MCORPUS_CST_PARSE_H_
