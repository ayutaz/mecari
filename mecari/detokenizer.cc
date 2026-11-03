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

#include "mecari/detokenizer.h"

#include <string>

#include "absl/algorithm/container.h"
#include "absl/strings/string_view.h"
#include "mecari/char_category/char_category.h"
#include "mecari/char_category/char_category_enum.h"
#include "mecari/corpus.pb.h"
#include "subako_nlp/unicode/utf8_decode.h"

namespace mecari {
namespace {
using ::subako_nlp::UnsafeFirstUtf8CodePoint;
using ::subako_nlp::UnsafeLastUtf8CodePoint;

bool IsSpaceCategory(int type) {
  return type == U_General_Zl || type == U_White_Space || type == U_General_Zp;
}

bool IsPunctCategory(int type) {
  return type == U_General_Pe || type == U_General_Ps || type == U_General_Po;
}

bool IsNoSpaceAroundCategory(int type) {
  return type == U_Han_L || type == U_Han_N || type == U_Hiragana_L ||
         type == U_Hangul_L || type == U_Katakana_L || type == U_General_Sc ||
         type == U_General_Sk || type == U_General_Sm || type == U_General_So ||
         type == U_General_Pc || type == U_General_Pd || type == U_General_Pe ||
         type == U_General_Pf || type == U_General_Pi || type == U_General_Po ||
         type == U_General_Ps;
}

}  // namespace

std::string Detokenize(const AnnotatedSentence& sentence) {
  if (sentence.tokens_size() == 0) return "";

  std::string result;
  for (const auto& token : sentence.tokens()) {
    if (token.has_preceding_space()) result += ' ';
    result.append(token.surface());
  }

  return result;
}

bool HasPrecedingSpace(absl::string_view left, absl::string_view right) {
  if (left.empty() || right.empty()) return false;

  const char32_t cp_a = UnsafeLastUtf8CodePoint(left);
  const int cat_a = GetCharacterCategoryAsEnum(cp_a);
  const char32_t cp_b = UnsafeFirstUtf8CodePoint(right);
  const int cat_b = GetCharacterCategoryAsEnum(cp_b);

  constexpr char32_t kSpacePunct[]{U',', U'.', U';', U'?', U'!'};
  if (absl::c_linear_search(kSpacePunct, cp_a) &&
      !(IsSpaceCategory(cat_b) || IsPunctCategory(cat_b))) {
    return true;
  }

  return !IsNoSpaceAroundCategory(cat_a) && !IsNoSpaceAroundCategory(cat_b);
}

}  // namespace mecari
