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

#include "mecari/counter_suffix/suffix_word_verbalizer.h"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/string.h"
#include "gloop/util/status/ret_check.h"
#include "mecari/counter_suffix/suffix_word_map.lite.fbs.h"
#include "mecari/counter_suffix/suffix_word_verbalizer.lite.fbs.h"
#include "mecari/counter_suffix/suffix_word_verbalizer_rules.h"
#include "mecari/counter_suffix/suffix_word_verbalizer_rules_matchers.lite.fbs.h"
#include "subako_nlp/unicode/utf8_decode.h"
#include "subako_nlp/unicode/utf8_encode.h"

namespace mecari::counter_suffix {

namespace {
using ::subako_nlp::DecodeUtf8;
using ::subako_nlp::UnsafeEncodeUtf8;

// Implementation of `str->string_view()` for Abseil string views.
absl::string_view FbStrView(const flatbuffers::String* str) {
  return absl::string_view(str->c_str(), str->size());
}

}  // namespace

absl::Status SuffixWordVerbalizer::Init(const SuffixWordVerbalizerData* data) {
  RET_CHECK(data != nullptr);
  RET_CHECK(data->suffix_word_map() != nullptr);
  suffix_word_map_ = data->suffix_word_map()->entries();
  RET_CHECK(suffix_word_map_ != nullptr);
  const auto* rules = data->verbalizer_rules();
  RET_CHECK(rules != nullptr);
  exception_rules_map_ = rules->exception_rules_map();
  exception_rules_values_ = rules->exception_rules_values();
  unidic_category_rule_map_ = rules->unidic_rules_map();
  unidic_category_rule_values_ = rules->unidic_rules_values();
  general_category_rules_ = rules->general_category_rules();
  return absl::OkStatus();
}

absl::StatusOr<bool> SuffixWordVerbalizer::Verbalize(
    absl::string_view number, absl::string_view suffix,
    std::string* number_reading_last_word, std::string* suffix_reading,
    std::size_t num_decimal_fraction_digits,
    absl::string_view code_point_before, std::string* diagnostics) const {
  std::string out_number_reading_last_word, out_suffix_reading;
  ABSL_ASSIGN_OR_RETURN(
      const bool modified,
      Verbalize(number, suffix, *number_reading_last_word, *suffix_reading,
                num_decimal_fraction_digits, code_point_before,
                &out_number_reading_last_word, &out_suffix_reading,
                diagnostics));
  if (modified) {
    *number_reading_last_word = std::move(out_number_reading_last_word);
    *suffix_reading = std::move(out_suffix_reading);
  }
  return modified;
}

absl::StatusOr<bool> SuffixWordVerbalizer::Verbalize(
    absl::string_view number, absl::string_view suffix,
    absl::string_view number_reading_last_word,
    absl::string_view suffix_reading, std::size_t num_decimal_fraction_digits,
    absl::string_view code_point_before,
    std::string* out_number_reading_last_word, std::string* out_suffix_reading,
    std::string* diagnostics) const {
  RET_CHECK_NE(out_number_reading_last_word, nullptr);
  RET_CHECK_NE(out_suffix_reading, nullptr);
  out_number_reading_last_word->assign(number_reading_last_word.data(),
                                       number_reading_last_word.size());

  absl::string_view normalized_suffix_reading = suffix_reading;
  const auto set_result = [=, &normalized_suffix_reading](
                              const NumberSuffixEuphony& match) {
    if (!match.number_suffix_replacement.empty()) {
      out_number_reading_last_word->replace(
          number_reading_last_word.size() -
              match.number_suffix_to_replace.size(),
          std::string::npos, match.number_suffix_replacement.data(),
          match.number_suffix_replacement.size());
    }
    internal::RewriteSuffixReading(normalized_suffix_reading,
                                   match.counter_change, out_suffix_reading);
    if (diagnostics != nullptr) {
      if (*out_number_reading_last_word != number_reading_last_word) {
        absl::StrAppend(diagnostics, "  number: ", number_reading_last_word,
                        " -> ", *out_number_reading_last_word, "\n");
      }
      if (*out_suffix_reading != suffix_reading) {
        absl::StrAppend(diagnostics, "  counter: ", suffix_reading, " -> ",
                        *out_suffix_reading);
      }
    }
    return *out_number_reading_last_word != number_reading_last_word ||
           *out_suffix_reading != suffix_reading;
  };
  const auto default_result = [=, &normalized_suffix_reading]() {
    out_suffix_reading->assign(normalized_suffix_reading.data(),
                               normalized_suffix_reading.size());
    return normalized_suffix_reading != suffix_reading;
  };

  // Exceptions:
  if (exception_rules_map_ != nullptr) {
    const auto* it = exception_rules_map_->LookupByKey(suffix);
    if (it == nullptr) {
      it = exception_rules_map_->LookupByKey(
          absl::StrCat(suffix, "\t", suffix_reading));
    }
    if (it != nullptr) {
      const auto* rule = (*exception_rules_values_)[it->value_index()];
      const auto match = ApplyExceptionRule(
          *rule, number, number_reading_last_word, code_point_before);
      if (match.found()) {
        if (diagnostics != nullptr) {
          absl::StrAppend(
              diagnostics, "Matched exception rule for number ", number, " (…",
              number_reading_last_word, ") and counter ", suffix,
              " (preceding code point is [", code_point_before, "]):\n");
        }
        return set_result(match);
      }
    }
  }

  // UniDic rules (may set `normalized_suffix_reading` even if no rule matches):
  {
    const auto* entry =
        suffix_word_map_->LookupByKey(absl::AsciiStrToLower(suffix));
    const SuffixWordMapWord* word =
        entry != nullptr ? entry->words()->LookupByKey(suffix_reading)
                         : nullptr;
    if (word != nullptr) {
      if (word->canonical_pron() != nullptr) {
        normalized_suffix_reading = FbStrView(word->canonical_pron());
        if (diagnostics != nullptr &&
            normalized_suffix_reading != suffix_reading) {
          absl::StrAppend(diagnostics, "Normalized suffix reading from ",
                          suffix_reading, " to ", normalized_suffix_reading,
                          "\n");
        }
      }
      if (word->unidic_category() != nullptr) {
        const auto rule_it = unidic_category_rule_map_->LookupByKey(
            FbStrView(word->unidic_category()));
        if (rule_it != nullptr) {
          const auto* rule =
              (*unidic_category_rule_values_)[rule_it->value_index()];
          const auto match =
              ApplyRule(*rule->num_pron(), num_decimal_fraction_digits,
                        number_reading_last_word);
          if (match.found()) {
            if (diagnostics != nullptr) {
              absl::StrAppend(diagnostics, "Matched UniDic rule for category ",
                              FbStrView(word->unidic_category()),
                              " and number reading suffix ",
                              number_reading_last_word, ":\n");
            }
            return set_result(match);
          }
          // If a UniDic category matched, do not fall back to general rules.
          return default_result();
        }
      }
    }
  }

  // General (fallback) rules:
  if (general_category_rules_ != nullptr) {
    ABSL_ASSIGN_OR_RETURN(
        const auto category,
        GetGeneralCounterCategory(suffix, normalized_suffix_reading));
    const auto it = general_category_rules_->LookupByKey(category);
    if (it != nullptr) {
      const auto match = ApplyRule(*it->num_pron(), num_decimal_fraction_digits,
                                   number_reading_last_word);
      if (match.found()) {
        if (diagnostics != nullptr) {
          absl::StrAppend(diagnostics, "Matched fallback rule for category ",
                          EnumNameGeneralCategory(category), " and suffix ",
                          suffix, " (", normalized_suffix_reading, "):\n");
        }
        return set_result(match);
      }
    }
  }

  return default_result();
}  // namespace counter_suffix

bool SuffixWordVerbalizer::IsCounterSuffix(
    absl::string_view suffix, absl::string_view suffix_reading) const {
  const auto* entry =
      suffix_word_map_->LookupByKey(absl::AsciiStrToLower(suffix));
  if (entry == nullptr) return false;
  const auto* info = entry->words()->LookupByKey(suffix_reading);
  return info != nullptr;
}

absl::StatusOr<std::optional<absl::string_view>>
SuffixWordVerbalizer::GetCounterSuffixType(
    absl::string_view suffix, absl::string_view suffix_reading) const {
  if (exception_rules_map_->LookupByKey(suffix) != nullptr) return suffix;
  const auto* entry =
      suffix_word_map_->LookupByKey(absl::AsciiStrToLower(suffix));
  if (entry == nullptr) return std::nullopt;
  const auto* info = entry->words()->LookupByKey(suffix_reading);
  if (info == nullptr) return std::nullopt;
  if (info->unidic_category() != nullptr)
    return FbStrView(info->unidic_category());

  ABSL_ASSIGN_OR_RETURN(const auto general_category,
                        GetGeneralCounterCategory(suffix, suffix_reading));
  return EnumNameGeneralCategory(general_category);
}

namespace internal {

namespace {

char32_t ToVoiced(char32_t w) {
  if ((w >= 0x304B && w <= 0x3061 && w % 2 == 1) ||  // "か-ち"
      (w >= 0x3064 && w <= 0x3068 && w % 2 == 0) ||  // "つ-と"
      (w >= 0x306F && w <= 0x307B && w % 3 == 0)) {  // "は-ほ"
    w += 1;
  } else if (w == 0x308F) {  // "わ" => "ば"
    w = 0x3070;
  }
  return w;
}

char32_t ToUnvoiced(char32_t w) {
  if (w >= 0x306F && w <= 0x307B && w % 3 == 0) {  // "は-ほ"
    w += 2;
  } else if (w == 0x308F) {  // "わ" => "ぱ"
    w = 0x3071;
  }
  return w;
}

}  // namespace

void RewriteSuffixReading(absl::string_view reading, CounterSuffixChange change,
                          std::string* out) {
  switch (change.type) {
    case CounterSuffixChange::NONE:
      out->assign(reading.data(), reading.size());
      return;
    case CounterSuffixChange::REPLACE:
      out->assign(change.replacement.data(), change.replacement.size());
      return;
    case CounterSuffixChange::VOICE:
    case CounterSuffixChange::DEVOICE:
      if (reading.empty()) {
        out->clear();
        return;
      }
      std::size_t mblen = 0;
      char32_t w = DecodeUtf8(reading, &mblen);
      char w_str[4];
      int w_len = UnsafeEncodeUtf8((change.type == CounterSuffixChange::VOICE)
                                       ? ToVoiced(w)
                                       : ToUnvoiced(w),
                                   &w_str[0]);
      out->clear();
      out->reserve(w_len + reading.size() - mblen);
      out->append(w_str, w_len);
      out->append(reading, mblen);
  }
}

}  // namespace internal

}  // namespace mecari::counter_suffix
