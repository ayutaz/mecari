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

#include "mecari/foreign_script/foreign_to_kana/short_string_prefix_map.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "absl/log/check.h"
#include "absl/numeric/bits.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/base.h"
#include "flatbuffers/vector.h"
#include "gloop/util/status/ret_check.h"
#include "mecari/foreign_script/foreign_to_kana/short_string_prefix_map.lite.fbs.h"

namespace mecari::foreign_to_kana {
namespace {

absl::string_view GetStringView(const ValueShortStringFb* s) {
  return absl::string_view(reinterpret_cast<const char*>(s->data()->data()),
                           s->length());
}

uint64_t GetKey(const KeyShortStringFb* s) {
  uint64_t raw;
  std::memcpy(&raw, s, sizeof(uint64_t));
#if FLATBUFFERS_LITTLEENDIAN
  return raw;
#else
  return absl::byteswap(raw);
#endif
}

uint64_t PackInput(absl::string_view input) {
  uint64_t raw = 0;
  std::memcpy(&raw, input.data(), input.size());
#if FLATBUFFERS_LITTLEENDIAN
  raw |= (static_cast<uint64_t>(input.size()) << 56);
  return absl::byteswap(raw);
#else
  raw |= static_cast<uint64_t>(len);
  return raw;
#endif
}

// Finds the index of `input` in
// `keys[group_offset:group_offset + group_count]`.
size_t FindIndex(const flatbuffers::Vector<const KeyShortStringFb*>& keys,
                 uint32_t group_offset, uint32_t group_count,
                 absl::string_view input) {
  const uint64_t packed_input = PackInput(input);
  auto begin = keys.begin() + group_offset;
  auto end = begin + group_count;

  // Linear search for small groups, binary search for large groups.
  if (group_count <= 64) {
    for (auto it = begin; it != end; ++it) {
      if (GetKey(*it) == packed_input) {
        return it - keys.begin();
      }
    }
  } else {
    auto it = std::lower_bound(begin, end, packed_input,
                               [](const KeyShortStringFb* lhs, uint64_t rhs) {
                                 return GetKey(lhs) < rhs;
                               });
    if (it != end && GetKey(*it) == packed_input) {
      return it - keys.begin();
    }
  }

  return std::size_t(-1);
}

}  // namespace

absl::StatusOr<ShortStringPrefixMap> ShortStringPrefixMap::Create(
    const ShortStringPrefixMapDataFb* data) {
  RET_QCHECK(data != nullptr);
  RET_QCHECK(data->keys() != nullptr);
  RET_QCHECK(data->values() != nullptr);
  RET_QCHECK(data->length_groups() != nullptr);
  RET_QCHECK(data->first_byte_groups() != nullptr);
  RET_QCHECK_EQ(data->first_byte_groups()->size(), 256);
  RET_QCHECK_EQ(data->keys()->size(), data->values()->size());

  return ShortStringPrefixMap{data->keys(), data->values(),
                              data->length_groups(), data->first_byte_groups(),
                              data->max_key_length()};
}

ShortStringPrefixMap::Match ShortStringPrefixMap::LongestPrefixMatch(
    absl::string_view input) const {
  if (input.empty()) return {{}, 0};
  const FirstByteGroupFb& b0_group =
      *first_byte_groups_->Get(static_cast<uint8_t>(input[0]));
  const size_t lg_offset = b0_group.lg_offset();
  for (size_t i = lg_offset, n = lg_offset + b0_group.lg_count(); i < n; ++i) {
    const LengthGroupFb& group = *length_groups_->Get(i);
    const size_t len = group.length();
    if (input.size() < len) continue;
    const size_t index =
        FindIndex(*keys_, group.offset(), group.count(), input.substr(0, len));
    if (index != std::size_t(-1)) {
      return {GetStringView(values_->Get(index)), len};
    }
  }
  return {{}, 0};
}

bool ShortStringPrefixMap::IsKeyPrefix(absl::string_view s) const {
  if (s.empty() || s.size() > max_key_length_) return false;
  const uint8_t b0 = static_cast<uint8_t>(s[0]);
  const FirstByteGroupFb* b0_group = first_byte_groups_->Get(b0);
  const size_t lg_count = b0_group->lg_count();
  if (lg_count == 0) return false;
  const size_t lg_offset = b0_group->lg_offset();

  // Pack `s` as if it were a key of length s.size(), for prefix comparison.
  // Keys within a length group are sorted by their packed uint64 value, where
  // the length byte is the most significant. For a key of length L to start
  // with s (length M <= L), we need its first M bytes to equal s's bytes.
  // We check this by masking off the irrelevant trailing bytes.
  //
  // PackInput stores: length in bits [63:56], then bytes b0..b(L-1) in
  // descending bit significance (b0 at [55:48], b1 at [47:40], ...).
  // To match any key that starts with s (length M), we compare only the top
  // M byte fields, masking out the bottom (L-M) byte fields and the length.
  const size_t s_len = s.size();

  for (size_t i = 0; i < lg_count; ++i) {
    const LengthGroupFb* group = length_groups_->Get(lg_offset + i);
    const size_t key_len = group->length();
    if (key_len < s_len) {
      // Length groups are sorted descending — once we reach keys shorter than
      // s, no longer key can follow.
      break;
    }

    // After byteswap, the packed uint64 layout is:
    //   bits [63:56] = b0 (first char)
    //   bits [55:48] = b1
    //   ...
    //   bits [7:0] = length
    // To compare only the first s_len characters, mask off the bottom
    // (8-s_len) bytes (which include the length and trailing zero bytes).
    const uint64_t byte_mask = ~0ULL << (8 * (8 - s_len));

    // Pack only the prefix bytes; the length byte (LSB) will be zeroed by mask.
    const uint64_t packed_prefix = PackInput(s) & byte_mask;

    // Search for a key in this length group whose first s_len bytes match s.
    // Since keys are sorted, keys starting with s form a contiguous range.
    // We binary-search for the first key >= packed_prefix (with length masked
    // to 0), then check it.
    auto begin = keys_->begin() + group->offset();
    auto end = begin + group->count();

    // Lower bound: first key whose first s_len bytes >= s bytes.
    auto it = std::lower_bound(
        begin, end, packed_prefix,
        [&byte_mask](const KeyShortStringFb* lhs, uint64_t rhs) {
          return (GetKey(lhs) & byte_mask) < rhs;
        });
    if (it != end && (GetKey(*it) & byte_mask) == packed_prefix) {
      return true;
    }
  }
  return false;
}

}  // namespace mecari::foreign_to_kana
