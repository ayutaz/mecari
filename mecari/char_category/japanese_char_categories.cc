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

#include "mecari/char_category/japanese_char_categories.h"

#include <cstddef>

#include "mecari/char_category/char_category.h"
#include "mecari/char_category/char_category_enum.h"
#include "mecari/text.h"

namespace mecari {

void JapaneseCharacterCategories::Populate(const TextSlice& text) {
  const auto& cp = text.code_points();
  const size_t size = cp.size();
  categories_.resize(size + 1);
  char* out = categories_.data();
  for (size_t i = 0; i < size; ++i) {
    *out++ = GetCharacterCategoryAsChar(cp[i]);
  }
  *out = CharacterCategoryAsChar(U_General_Other);
}

}  // namespace mecari
