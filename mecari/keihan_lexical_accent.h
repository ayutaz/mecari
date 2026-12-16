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

#ifndef MECARI_KEIHAN_LEXICAL_ACCENT_H_
#define MECARI_KEIHAN_LEXICAL_ACCENT_H_

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>

#include "absl/log/check.h"
#include "absl/numeric/bits.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"

namespace mecari {

// A Keihan-type (京阪式) lexical accent in Ueno notation: the register
// (H = high onset 高起式, L = low onset 低起式) and the down-pitch position
// `type` (0 = none), e.g. H0, H1, H2, L0, L2, L3. There is no L1: a low-onset
// word cannot fall right after its first mora.
struct KeihanLexicalAccent {
  bool low_onset = false;
  uint8_t type = 0;

  friend bool operator==(const KeihanLexicalAccent&,
                         const KeihanLexicalAccent&) = default;
};

inline constexpr uint8_t kMaxKeihanLexicalAccentType = 31;

// Compact code of a Keihan lexical accent: `(low_onset << 5) | type`, 0..63.
constexpr uint8_t KeihanLexicalAccentCode(KeihanLexicalAccent accent) {
  return static_cast<uint8_t>((accent.low_onset ? 0x20 : 0) |
                              (accent.type & kMaxKeihanLexicalAccentType));
}
constexpr KeihanLexicalAccent KeihanLexicalAccentFromCode(uint8_t code) {
  return {.low_onset = (code & 0x20) != 0,
          .type = static_cast<uint8_t>(code & kMaxKeihanLexicalAccentType)};
}

// In the compiled lexicon, a pron part's lexical accent values below this
// offset are Tokyo-type accent types, and values from this offset on are
// Keihan-type accents (`kKeihanLexicalAccentLexiconOffset + code`). Tokyo-type
// lexicons never have such values, so they are encoded as before.
inline constexpr uint32_t kKeihanLexicalAccentLexiconOffset = 96;

// Parses a Ueno-notation label ("H0", "L2", ...). L1, a type above
// `kMaxKeihanLexicalAccentType` and malformed labels are errors.
absl::StatusOr<KeihanLexicalAccent> ParseKeihanLexicalAccent(
    absl::string_view label);

// Formats a Keihan lexical accent in Ueno notation ("H0", "L2", ...).
std::string KeihanLexicalAccentToString(KeihanLexicalAccent accent);

// A set of Keihan lexical accents, iterated in the order of their codes
// (H0, H1, ..., L0, L2, ...).
class KeihanLexicalAccents {
  using MaskT = uint64_t;

 public:
  class Iterator {
   public:
    using iterator_category = std::forward_iterator_tag;
    using value_type = KeihanLexicalAccent;
    using pointer = void;
    using reference = value_type;
    using difference_type = int;

    Iterator() = default;
    explicit Iterator(MaskT mask) : mask_(mask) {}

    value_type operator*() const {
      return KeihanLexicalAccentFromCode(
          static_cast<uint8_t>(absl::countr_zero(mask_)));
    }
    Iterator& operator++() {
      DCHECK_NE(mask_, 0);
      mask_ &= mask_ - 1;
      return *this;
    }
    Iterator operator++(int) {
      Iterator result = *this;
      ++(*this);
      return result;
    }
    bool operator==(const Iterator& other) const {
      return mask_ == other.mask_;
    }

   private:
    MaskT mask_ = 0;
  };
  using value_type = KeihanLexicalAccent;

  KeihanLexicalAccents() = default;

  // Adds an accent. Types above `kMaxKeihanLexicalAccentType` are ignored.
  void Add(KeihanLexicalAccent accent) {
    if (accent.type > kMaxKeihanLexicalAccentType) return;
    mask_ |= MaskT{1} << KeihanLexicalAccentCode(accent);
  }

  // Builds the set from compact codes (`KeihanLexicalAccentCode()`).
  template <typename UInt>
  static KeihanLexicalAccents FromCodes(absl::Span<const UInt> codes) {
    KeihanLexicalAccents result;
    for (const UInt code : codes) {
      if (code < 64) result.mask_ |= MaskT{1} << code;
    }
    return result;
  }

  Iterator begin() const { return Iterator(mask_); }
  Iterator end() const { return Iterator(0); }
  size_t size() const { return absl::popcount(mask_); }
  bool empty() const { return mask_ == 0; }

  bool operator==(const KeihanLexicalAccents& other) const = default;

 private:
  MaskT mask_ = 0;
};

static_assert(std::forward_iterator<KeihanLexicalAccents::Iterator>);

}  // namespace mecari

#endif  // MECARI_KEIHAN_LEXICAL_ACCENT_H_
