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

#ifndef MECARI_COUNTER_SUFFIX_SUFFIX_WORD_VERBALIZER_RULES_H_
#define MECARI_COUNTER_SUFFIX_SUFFIX_WORD_VERBALIZER_RULES_H_

#include <cstddef>

#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffers.h"
#include "flatbuffers/vector.h"
#include "google/protobuf/repeated_field.h"
#include "mecari/counter_suffix/suffix_word_verbalizer_rules.lite.fbs.h"
#include "mecari/counter_suffix/suffix_word_verbalizer_rules_matchers.lite.fbs.h"
#include "mecari/text.h"

namespace mecari {
namespace counter_suffix {

absl::StatusOr<GeneralCategory> GetGeneralCounterCategory(
    absl::string_view suffix, absl::string_view suffix_reading);

struct CounterSuffixChange {
  enum Type {
    NONE = 0,
    VOICE,
    DEVOICE,
    REPLACE,
  };
  CounterSuffixChange() : type(NONE) {}
  Type type;
  absl::string_view replacement;
};

struct NumberSuffixEuphony {
  bool found() const {
    return !number_suffix_replacement.empty() ||
           counter_change.type != CounterSuffixChange::NONE || preserve;
  }

  // The part of the number's last word's reading to replace.
  absl::string_view number_suffix_to_replace;

  // What to replace the `number_suffix_to_replace` reading with.
  absl::string_view number_suffix_replacement;

  // Whether to replace the counter, voice/devoice its first mora, or
  // leave it unchanged.
  CounterSuffixChange counter_change;

  // Whether to preserve the prons and abort further matching.
  bool preserve = false;
};

NumberSuffixEuphony ApplyExceptionRule(
    const ExceptionRuleValue& rule, absl::string_view number,
    absl::string_view number_reading_last_word,
    absl::string_view code_point_before);

NumberSuffixEuphony ApplyRule(
    const flatbuffers::Vector<flatbuffers::Offset<NumPronSuffixMatcher>>&
        matchers,
    std::size_t num_decimal_fraction_digits, absl::string_view number_reading);

}  // namespace counter_suffix
}  // namespace mecari

#endif  // MECARI_COUNTER_SUFFIX_SUFFIX_WORD_VERBALIZER_RULES_H_
