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

#ifndef MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_ROMAJI_TO_KANA_H_
#define MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_ROMAJI_TO_KANA_H_

#include <string>

#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"

namespace mecari::foreign_to_kana {

// Converts our specific Romaji format to Hiragana.
// Applies preprocessing to handle macrons and gemination at end of word.
//
// This is NOT a general-purpose Romaji-to-Hiragana converter, the "romaji"
// here is an internal format of the `foreign_to_kana` library.
absl::StatusOr<std::string> RomajiToHiragana(absl::string_view romaji);

// Returns true if and only if `romaji` can be successfully converted by
// `RomajiToHiragana`.
bool CanConvertRomajiToHiragana(absl::string_view romaji);

}  // namespace mecari::foreign_to_kana

#endif  // MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_ROMAJI_TO_KANA_H_
