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

#include "mecari/keihan_lexical_accent.h"

#include <cstdint>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"

namespace mecari {

absl::StatusOr<KeihanLexicalAccent> ParseKeihanLexicalAccent(
    absl::string_view label) {
  const auto error = [label](absl::string_view reason) {
    return absl::InvalidArgumentError(absl::StrCat(
        "Invalid Keihan-type lexical accent \"", label, "\": ", reason));
  };
  if (label.size() < 2 || (label[0] != 'H' && label[0] != 'L')) {
    return error("expected H or L followed by the down-pitch position");
  }
  const absl::string_view digits = label.substr(1);
  for (const char c : digits) {
    if (!absl::ascii_isdigit(static_cast<unsigned char>(c))) {
      return error("the down-pitch position must be digits");
    }
  }
  uint32_t type = 0;
  if (!absl::SimpleAtoi(digits, &type) || type > kMaxKeihanLexicalAccentType) {
    return error(absl::StrCat("the down-pitch position must be at most ",
                              kMaxKeihanLexicalAccentType));
  }
  const bool low_onset = label[0] == 'L';
  if (low_onset && type == 1) {
    return error(
        "L1 does not exist (a low-onset word cannot fall after "
        "its first mora)");
  }
  return KeihanLexicalAccent{.low_onset = low_onset,
                             .type = static_cast<uint8_t>(type)};
}

std::string KeihanLexicalAccentToString(KeihanLexicalAccent accent) {
  return absl::StrCat(accent.low_onset ? "L" : "H", accent.type);
}

}  // namespace mecari
