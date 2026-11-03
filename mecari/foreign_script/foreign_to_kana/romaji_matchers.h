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

#ifndef MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_ROMAJI_MATCHERS_H_
#define MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_ROMAJI_MATCHERS_H_

#include <cstdint>
#include <initializer_list>

namespace mecari::foreign_to_kana {

constexpr bool IsRomajiVowel(char c) {
  constexpr auto kMask = []() -> uint32_t {
    uint32_t mask = 0;
    for (char c : {'a', 'i', 'u', 'e', 'o'}) {
      mask |= (1U << (c - 'a'));
    }
    return mask;
  }();

  const uint32_t val = static_cast<uint8_t>(c) - 'a';
  return val <= 25 && ((kMask >> val) & 1);
}

constexpr bool IsGeminatable(char c) {
  constexpr auto kGeminatableMask = []() -> uint32_t {
    uint32_t mask = 0;
    // Valid geminatable consonants:
    for (char c : {'b', 'c', 'd', 'f', 'g', 'h', 'j', 'k', 'm', 'p', 'r', 's',
                   't', 'v', 'w', 'z'}) {
      mask |= (1U << (c - 'a'));
    }
    return mask;
  }();

  const uint32_t val = static_cast<uint8_t>(c) - 'a';
  return val <= 25 && ((kGeminatableMask >> val) & 1);
}

}  // namespace mecari::foreign_to_kana

#endif  // MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_ROMAJI_MATCHERS_H_
