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

#include <cstdint>
#include <string>

#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/statusor.h"
#include "absl/strings/match.h"
#include "absl/strings/string_view.h"
#include "absl/strings/strip.h"
#include "mecari/special_prons.h"

namespace mecari {

namespace {

constexpr absl::string_view kSilS = "sil-s";
constexpr absl::string_view kSilM = "sil-m";
constexpr absl::string_view kSilL = "sil-l";
constexpr absl::string_view kChoonpu = "ー";

constexpr uint8_t kChoonpuCode = kJapanesePronunciationNumSpecialCodes;

// All kana have 0xE3 as the first code unit.
constexpr uint8_t kKanaCodeUnit = 0xE3;

// Hiragana that have \x81 as the second code unit.
constexpr uint8_t kHiraganaGroup1CodeUnit2 = 0x81;
constexpr uint8_t kHiraganaGroup1CodeUnit3Min = 0x81;
constexpr uint8_t kHiraganaGroup1CodeUnit3Max = 0xBF;
constexpr uint8_t kHiraganaGroup1Size =
    kHiraganaGroup1CodeUnit3Max - kHiraganaGroup1CodeUnit3Min + 1;  // 63

// Hiragana that have \x82 as the second code unit.
constexpr uint8_t kHiraganaGroup2CodeUnit2 = 0x82;
constexpr uint8_t kHiraganaGroup2CodeUnit3Min = 0x80;
constexpr uint8_t kHiraganaGroup2CodeUnit3Max = 0x96;
constexpr uint8_t kHiraganaGroup2Size =
    kHiraganaGroup2CodeUnit3Max - kHiraganaGroup2CodeUnit3Min + 1;  // 23

// Chōonpu code units
constexpr uint8_t kChoonpuCodeUnit2 = 0x83;
constexpr uint8_t kChoonpuCodeUnit3 = 0xBC;

// `+ 1` is for the Choonpu
constexpr uint8_t kFirstHiraganaCode =
    kJapanesePronunciationNumSpecialCodes + 1;

}  // namespace

// Consumes the first pronunciation symbol and return its code.
absl::StatusOr<uint8_t> ToJapanesePronunciationSymbolCode(
    absl::string_view& input) {
  if (input.size() >= 3) {
    if (absl::ConsumePrefix(&input, kEmptyPron))
      return kJapanesePronunciationEmptyPronCode;
    if (absl::StartsWith(input, "sil-")) {
      if (input.size() >= 5) {
        switch (input[4]) {
          case 's':
            input.remove_prefix(5);
            return kJapanesePronunciationSilShortCode;
          case 'm':
            input.remove_prefix(5);
            return kJapanesePronunciationSilMediumCode;
          case 'l':
            input.remove_prefix(5);
            return kJapanesePronunciationSilLongCode;
        }
      }
    } else if (static_cast<uint8_t>(input[0]) == kKanaCodeUnit) {
      // Allowed symbols are from E3 81 81 (U+3041) to E3 82 96 (U+3096) plus
      // E3 83 BC (U+30FC)
      // https://en.wikipedia.org/wiki/Hiragana_(Unicode_block)
      switch (static_cast<uint8_t>(input[1])) {
        case kHiraganaGroup1CodeUnit2:
          if (static_cast<uint8_t>(input[2]) >= kHiraganaGroup1CodeUnit3Min &&
              static_cast<uint8_t>(input[2]) <= kHiraganaGroup1CodeUnit3Max) {
            const uint8_t result =
                static_cast<uint8_t>(input[2]) -
                (kHiraganaGroup1CodeUnit3Min - kFirstHiraganaCode);
            input.remove_prefix(3);
            return result;
          }
          break;
        case kHiraganaGroup2CodeUnit2:
          if (static_cast<uint8_t>(input[2]) >= kHiraganaGroup2CodeUnit3Min &&
              static_cast<uint8_t>(input[2]) <= kHiraganaGroup2CodeUnit3Max) {
            const uint8_t result =
                static_cast<uint8_t>(input[2]) -
                (kHiraganaGroup2CodeUnit3Min - kFirstHiraganaCode) +
                kHiraganaGroup1Size;
            input.remove_prefix(3);
            return result;
          }
          break;
        case kChoonpuCodeUnit2:
          if (static_cast<uint8_t>(input[2]) == kChoonpuCodeUnit3) {
            const uint8_t result = kJapanesePronunciationNumSpecialCodes;
            input.remove_prefix(3);
            return result;
          }
          break;
      }
    }
  }
  return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
         << "Input does not begin with a Hiragana, sil-s, sil-m, sil-l, or ∅: ["
         << input << "]";
}

// Returns the symbol corresponding to the given code.
absl::StatusOr<std::string> FromJapanesePronunciationSymbolCode(uint8_t code) {
  switch (code) {
    case kJapanesePronunciationEmptyPronCode:
      return std::string(kEmptyPron);
    case kJapanesePronunciationSilShortCode:
      return std::string(kSilS);
    case kJapanesePronunciationSilMediumCode:
      return std::string(kSilM);
    case kJapanesePronunciationSilLongCode:
      return std::string(kSilL);
    case kChoonpuCode:
      return std::string(kChoonpu);
    default:
      if (code >= kFirstHiraganaCode) {
        if (code < kFirstHiraganaCode + kHiraganaGroup1Size) {
          return std::string({static_cast<char>(kKanaCodeUnit),
                              static_cast<char>(kHiraganaGroup1CodeUnit2),
                              static_cast<char>(kHiraganaGroup1CodeUnit3Min +
                                                (code - kFirstHiraganaCode))});
        } else if (code < kFirstHiraganaCode + kHiraganaGroup1Size +
                              kHiraganaGroup2Size) {
          return std::string({static_cast<char>(kKanaCodeUnit),
                              static_cast<char>(kHiraganaGroup2CodeUnit2),
                              static_cast<char>(kHiraganaGroup2CodeUnit3Min +
                                                (code - kFirstHiraganaCode -
                                                 kHiraganaGroup1Size))});
        }
      }
  }
  return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
         << "unknown code " << static_cast<int>(code);
}

}  // namespace mecari
