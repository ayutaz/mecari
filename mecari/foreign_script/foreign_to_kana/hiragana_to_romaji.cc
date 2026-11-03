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

#include "mecari/foreign_script/foreign_to_kana/hiragana_to_romaji.h"

#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "mecari/foreign_script/foreign_to_kana/hiragana_to_romaji_data.h"
#include "mecari/foreign_script/foreign_to_kana/short_string_prefix_map.h"

namespace mecari::foreign_to_kana {
namespace {
constexpr absl::string_view kSmallTsu = "っ";
constexpr absl::string_view kN = "ん";
}  // namespace

absl::StatusOr<std::string> HiraganaToRomaji(absl::string_view hiragana) {
  const ShortStringPrefixMap& trie_map = GetEmbeddedHiraganaToRomajiData();
  std::string result;
  while (!hiragana.empty()) {
    // Find the longest prefix match.
    const ShortStringPrefixMap::Match match =
        trie_map.LongestPrefixMatch(hiragana);
    if (match.key_len == 0) {
      return absl::InvalidArgumentError(
          absl::StrCat("Unknown Hiragana input: ", hiragana.substr(0, 6)));
    }
    const absl::string_view best_key = hiragana.substr(0, match.key_len);
    if (best_key == kSmallTsu) {
      // っ: geminate the first consonant of the following mora.
      const absl::string_view rest = hiragana.substr(best_key.size());
      if (!rest.empty()) {
        // Try to find the romaji of the next mora (longest prefix of rest).
        const ShortStringPrefixMap::Match next_match =
            trie_map.LongestPrefixMatch(rest);
        if (!next_match.value.empty()) {
          result += next_match.value[0];
          hiragana.remove_prefix(best_key.size());
          continue;
        }
      }
    }

    absl::StrAppend(&result, match.value);
    hiragana.remove_prefix(best_key.size());

    if (best_key == kN) {
      // ん: insert '.' before a following vowel, 'y' mora, or at the end.
      if (hiragana.empty()) {
        result += '.';
      } else {
        const ShortStringPrefixMap::Match next_match =
            trie_map.LongestPrefixMatch(hiragana);
        if (!next_match.value.empty()) {
          const char next_first = next_match.value[0];
          if (next_first == 'a' || next_first == 'i' || next_first == 'u' ||
              next_first == 'e' || next_first == 'o' || next_first == 'y') {
            result += '.';
          }
        }
      }
    }
  }
  return result;
}

}  // namespace mecari::foreign_to_kana
