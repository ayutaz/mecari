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

#ifndef MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_SHORT_STRING_PREFIX_MAP_H_
#define MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_SHORT_STRING_PREFIX_MAP_H_

#include <cstddef>
#include <cstdint>

#include "absl/base/attributes.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/vector.h"
#include "mecari/foreign_script/foreign_to_kana/short_string_prefix_map.lite.fbs.h"

namespace mecari::foreign_to_kana {

// A string-to-string map optimized for short keys (up to 7 bytes), backed by a
// flatbuffer of inline KeyShortStringFb/ValueShortStringFb structs, precomputed
// length groups, and a 256-element LUT.
class ShortStringPrefixMap {
 public:
  static absl::StatusOr<ShortStringPrefixMap> Create(
      const ShortStringPrefixMapDataFb* data ABSL_ATTRIBUTE_LIFETIME_BOUND);

  struct Match {
    absl::string_view value;
    size_t key_len;
  };

  // Finds the longest prefix of `input` that exists in the map.
  Match LongestPrefixMatch(absl::string_view input) const;

  // Returns the maximum length of any key in the map.
  size_t max_key_length() const { return max_key_length_; }

  // Returns true if `s` is a prefix (either proper prefix or exact match) of at
  // least one key in the map. Used to determine ambiguous cut points when
  // parsing romaji right-to-left.
  bool IsKeyPrefix(absl::string_view s) const;

 private:
  ShortStringPrefixMap(
      const flatbuffers::Vector<const KeyShortStringFb*>* keys,
      const flatbuffers::Vector<const ValueShortStringFb*>* values,
      const flatbuffers::Vector<const LengthGroupFb*>* length_groups,
      const flatbuffers::Vector<const FirstByteGroupFb*>* first_byte_groups,
      uint32_t max_key_length)
      : keys_(keys),
        values_(values),
        length_groups_(length_groups),
        first_byte_groups_(first_byte_groups),
        max_key_length_(max_key_length) {}

  const flatbuffers::Vector<const KeyShortStringFb*>* keys_;
  const flatbuffers::Vector<const ValueShortStringFb*>* values_;
  const flatbuffers::Vector<const LengthGroupFb*>* length_groups_;
  const flatbuffers::Vector<const FirstByteGroupFb*>* first_byte_groups_;
  uint32_t max_key_length_;
};

}  // namespace mecari::foreign_to_kana
#endif  // MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_SHORT_STRING_PREFIX_MAP_H_
