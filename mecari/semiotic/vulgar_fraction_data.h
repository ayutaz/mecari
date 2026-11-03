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

#ifndef MECARI_SEMIOTIC_VULGAR_FRACTION_DATA_H_
#define MECARI_SEMIOTIC_VULGAR_FRACTION_DATA_H_

#include <cstdint>
#include <optional>

#include "absl/strings/string_view.h"

namespace mecari {

struct VulgarFractionValue {
  std::uint8_t numerator;    // range: [0, 9]
  std::uint8_t denominator;  // range: [1, 10]
};

// If the input is one of the Unicode vulgar fractions,
// returns the value of the fraction. Unicode vulgar fractions are:
// ½, ⅓, ⅔, ¼, ¾, ⅕, ⅖, ⅗, ⅘, ⅙, ⅚, ⅐, ⅛, ⅜, ⅝, ⅞, ⅑, ⅒.
std::optional<VulgarFractionValue> GetVulgarFractionValue(
    absl::string_view input);

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_VULGAR_FRACTION_DATA_H_
