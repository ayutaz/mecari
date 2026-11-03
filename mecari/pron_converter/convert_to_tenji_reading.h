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

#ifndef MECARI_PRON_CONVERTER_CONVERT_TO_TENJI_READING_H_
#define MECARI_PRON_CONVERTER_CONVERT_TO_TENJI_READING_H_

#include <string>

#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/pron_converter/pron_aligner_data.h"

namespace mecari {

// Converts a reading + pron to a Tenji reading.
//
// In Tenji, only certain long vowels are represented as choonpu (ー).
// Particles は and へ, but not を, are represented as prons in Tenji.
// Everything else is represented as readings.
//
// If the reading is empty, returns the pron.
// If the pron is empty, returns the reading.
// If the reading and pron are not the same length, returns the reading.
//
// Examples:
//   ConvertToTenjiReading("とうきょう", "とーきょー") => "とーきょー"
//   ConvertToTenjiReading("へいせい", "へーせー") => "へいせい"
absl::StatusOr<std::string> ConvertToTenjiReading(absl::string_view reading,
                                                  absl::string_view pron);

// Returns true if `surface` contains archaic kana ゐ, ゑ, ヰ, or ヱ.
bool HasArchaicWiWe(absl::string_view surface);

// Preserves the archaic prons of ゐ and ゑ.
// This is useful for Tenji, where we want to preserve the original reading
// to allow users to distinguish between ゐ and い, and ゑ and え.
void PreserveArchaicWiWe(
    const japanese_pron_aligner::PronAlignerData& pron_aligner_data,
    absl::string_view surface, std::string& pron);

}  // namespace mecari

#endif  // MECARI_PRON_CONVERTER_CONVERT_TO_TENJI_READING_H_
