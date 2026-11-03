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

#include "mecari/foreign_script/foreign_to_kana/romaji_to_kana.h"

#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "mecari/foreign_script/foreign_to_kana/romaji_matchers.h"
#include "mecari/foreign_script/foreign_to_kana/romaji_to_hiragana_data.h"
#include "mecari/foreign_script/foreign_to_kana/short_string_prefix_map.h"

namespace mecari::foreign_to_kana {
namespace {

constexpr absl::string_view kSmallTsu = "っ";

// Appends converted Hiragana to `*out` (if kHasOut is true) and returns true on
// success. When kHasOut is false the function only validates that the Romaji
// can be converted.
template <bool kHasOut>
bool ConvertRomaji(absl::string_view romaji, std::string* out) {
  const ShortStringPrefixMap& data = GetEmbeddedRomajiToHiraganaData();
  // Strip trailing ' which signals end-of-word abrupt stop (っ).
  const bool ends_with_small_tsu = !romaji.empty() && romaji.back() == '\'';
  if (ends_with_small_tsu) romaji.remove_suffix(1);

  while (!romaji.empty()) {
    // Skip '.' separators (used by HiraganaToRomaji around ん before vowels).
    if (romaji[0] == '.') {
      romaji.remove_prefix(1);
      continue;
    }

    // Check for consonant gemination first (e.g. "kk" → っ + "k…").
    if (romaji.size() >= 2 && romaji[0] == romaji[1] &&
        IsGeminatable(romaji[0])) {
      romaji.remove_prefix(1);
      const ShortStringPrefixMap::Match match = data.LongestPrefixMatch(romaji);
      if (match.key_len == 0) return false;
      if constexpr (kHasOut) {
        absl::StrAppend(out, kSmallTsu, match.value);
      }
      romaji.remove_prefix(match.key_len);
      continue;
    }

    // Try direct longest prefix match.
    const ShortStringPrefixMap::Match match = data.LongestPrefixMatch(romaji);

    if (match.key_len > 0) {
      if constexpr (kHasOut) {
        absl::StrAppend(out, match.value);
      }
      romaji.remove_prefix(match.key_len);
      continue;
    }

    return false;
  }

  if constexpr (kHasOut) {
    if (ends_with_small_tsu) absl::StrAppend(out, kSmallTsu);
  }
  return true;
}

}  // namespace

absl::StatusOr<std::string> RomajiToHiragana(absl::string_view romaji) {
  std::string result;
  result.reserve(romaji.size() * 3);
  if (!ConvertRomaji<true>(romaji, &result)) {
    return absl::InvalidArgumentError(
        absl::StrCat("Failed to convert Romaji: ", romaji));
  }
  return result;
}

bool CanConvertRomajiToHiragana(absl::string_view romaji) {
  return ConvertRomaji<false>(romaji, /*out=*/nullptr);
}

}  // namespace mecari::foreign_to_kana
