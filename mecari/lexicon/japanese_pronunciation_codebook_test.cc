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

#include "mecari/lexicon/japanese_pronunciation_codebook.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

#include "absl/status/status_matchers.h"
#include "absl/strings/match.h"
#include "absl/strings/str_format.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/unicode/utf8_decode.h"

namespace mecari {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::testing::IsEmpty;
using ::testing::Not;

constexpr std::array<absl::string_view, 91> kEncodableSymbols = {
    // Empty pron:
    "∅",
    // Silences:
    "sil-s", "sil-m", "sil-l",
    // Choonpu (vowel elongation):
    "ー",
    // Hiragana:
    "ぁ", "あ", "ぃ", "い", "ぅ", "う", "ぇ", "え", "ぉ", "お", "か", "が",
    "き", "ぎ", "く", "ぐ", "け", "げ", "こ", "ご", "さ", "ざ", "し", "じ",
    "す", "ず", "せ", "ぜ", "そ", "ぞ", "た", "だ", "ち", "ぢ", "っ", "つ",
    "づ", "て", "で", "と", "ど", "な", "に", "ぬ", "ね", "の", "は", "ば",
    "ぱ", "ひ", "び", "ぴ", "ふ", "ぶ", "ぷ", "へ", "べ", "ぺ", "ほ", "ぼ",
    "ぽ", "ま", "み", "む", "め", "も", "ゃ", "や", "ゅ", "ゆ", "ょ", "よ",
    "ら", "り", "る", "れ", "ろ", "ゎ", "わ", "ゐ", "ゑ", "を", "ん", "ゔ",
    "ゕ", "ゖ"};

using JapanesePronunciationCodeBookSymbolTest =
    testing::TestWithParam<absl::string_view>;

TEST_P(JapanesePronunciationCodeBookSymbolTest, RoundTripEncodable) {
  absl::string_view encoded = GetParam();
  ABSL_ASSERT_OK_AND_ASSIGN(const uint8_t code,
                            ToJapanesePronunciationSymbolCode(encoded));
  EXPECT_THAT(encoded, IsEmpty());
  EXPECT_THAT(FromJapanesePronunciationSymbolCode(code),
              IsOkAndHolds(GetParam()));
}

INSTANTIATE_TEST_SUITE_P(
    Symbol, JapanesePronunciationCodeBookSymbolTest,
    testing::ValuesIn(kEncodableSymbols.begin(), kEncodableSymbols.end()),
    [](const testing::TestParamInfo<absl::string_view>& info) {
      if (absl::StartsWith(info.param, "sil")) {
        std::string result = std::string(info.param);
        result[3] = '_';
        return result;
      }
      size_t cp_len;
      char32_t cp = ::subako_nlp::DecodeUtf8(info.param, &cp_len);
      return absl::StrFormat("U_%04hX", static_cast<uint32_t>(cp));
    });

TEST(JapanesePronunciationCodeBookTest, MaxCode) {
  EXPECT_THAT(
      FromJapanesePronunciationSymbolCode(kJapanesePronunciationMaxCode),
      IsOkAndHolds(kEncodableSymbols.back()));
  EXPECT_THAT(
      FromJapanesePronunciationSymbolCode(kJapanesePronunciationMaxCode + 1),
      Not(IsOk()));
}

}  // namespace
}  // namespace mecari
