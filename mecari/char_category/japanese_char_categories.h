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

#ifndef MECARI_CHAR_CATEGORY_JAPANESE_CHAR_CATEGORIES_H_
#define MECARI_CHAR_CATEGORY_JAPANESE_CHAR_CATEGORIES_H_

#include <cstddef>
#include <vector>

#include "absl/strings/string_view.h"
#include "mecari/char_category/char_category.h"
#include "mecari/char_category/char_category_enum.h"
#include "mecari/text.h"

namespace mecari {

// Character category of each code point.
// See `char_category.h`.
class JapaneseCharacterCategories {
 public:
  JapaneseCharacterCategories() = default;
  explicit JapaneseCharacterCategories(const TextSlice& text) {
    Populate(text);
  }
  explicit JapaneseCharacterCategories(const Text& text)
      : JapaneseCharacterCategories(TextSlice(text)) {}

  // One element per code point.
  // See `char_category.h`.
  //
  // Includes an additional element at the end (U_General_Other).
  const std::vector<char>& categories() const { return categories_; }

  // Index the code point index (not a UTF-8 code unit index).
  // Requires: i ≤ text length.
  char operator[](std::size_t index) const { return categories_[index]; }

  // The number of code points. 1 less than the number of categories.
  std::size_t num_code_points() const {
    return categories_.empty() ? 0 : categories_.size() - 1;
  }

  // Whether the character at index is Unicode whitespace.
  //
  // Characters with the Unicode White_Space binary property are considered
  // whitespace (mapped to U_White_Space).
  bool is_whitespace(int index) const {
    constexpr char kWs = CharacterCategoryAsChar(U_White_Space);
    return categories_[index] == kWs;
  }

  // Skip whitespaces and returns the valid index.
  int SkipWhitespaces(int pos) const {
    const std::size_t len = num_code_points();
    for (std::size_t n = pos; n < len; ++n)
      if (!is_whitespace(n)) return n;
    return len;
  }

  // Skip whitespaces backward and returns the index of the first non-space code
  // point.
  int SkipWhitespacesBackward(int pos) const {
    for (int n = pos; n >= 0; --n)
      if (!is_whitespace(n)) return n;
    return 0;
  }

  // Returns the index of the last preceding space,
  // or `pos` if there are none.
  //
  // If there are multiple spaces just before pos, returns the index of the
  // left-most one.
  int FindLastPrecedingSpace(int pos) const {
    for (int n = pos - 1; n >= 0; --n)
      if (!is_whitespace(n)) return n + 1;
    return 0;
  }

  // Returns the substring of character_category at the span of [begin, end).
  // `begin` and `end` are the code point indices (not UTF8 byte indices).
  absl::string_view slice(int begin, int end) const {
    return absl::string_view(categories_.data() + begin, end - begin);
  }

  void Populate(const TextSlice& text);
  void Clear() { categories_.clear(); }

 private:
  std::vector<char> categories_;
};

}  // namespace mecari

#endif  // MECARI_CHAR_CATEGORY_JAPANESE_CHAR_CATEGORIES_H_
