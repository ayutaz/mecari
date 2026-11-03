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

#include "mecari/semiotic/vulgar_fraction_data.h"

#include <optional>

#include "absl/strings/string_view.h"

namespace mecari {

std::optional<VulgarFractionValue> GetVulgarFractionValue(
    absl::string_view input) {
  if (input.size() == 2 && input[0] == '\xC2') {
    const char code_unit = input[1];
    constexpr char kLatin1SupplementStart = '\xBC';
    constexpr char kLatin1SupplementSize = 3;
    static const VulgarFractionValue kLatin1Supplement[kLatin1SupplementSize] =
        {{1, 4}, {1, 2}, {3, 4}};
    if (code_unit >= kLatin1SupplementStart &&
        code_unit < kLatin1SupplementStart + kLatin1SupplementSize) {
      return kLatin1Supplement[code_unit - kLatin1SupplementStart];
    }
  } else if (input.size() == 3 && input[0] == '\xE2' && input[1] == '\x85') {
    const char code_unit = input[2];
    constexpr char kNumberFormsStart = '\x90';
    constexpr char kNumberFormsSize = 15;
    static const VulgarFractionValue kNumberForms[kNumberFormsSize] = {
        {1, 7}, {1, 9}, {1, 10}, {1, 3}, {2, 3}, {1, 5}, {2, 5}, {3, 5},
        {4, 5}, {1, 6}, {5, 6},  {1, 8}, {3, 8}, {5, 8}, {7, 8}};
    if (code_unit >= kNumberFormsStart &&
        code_unit < kNumberFormsStart + kNumberFormsSize) {
      return kNumberForms[code_unit - kNumberFormsStart];
    }
  }
  return std::nullopt;
}

}  // namespace mecari
