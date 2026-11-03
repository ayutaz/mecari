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

#include "mecari/semiotic/japanese_populate_dates.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "absl/container/inlined_vector.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/source_location.h"
#include "absl/types/span.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/semiotic/japanese_base_populator.h"
#include "mecari/semiotic/japanese_date_verbalization.h"
#include "mecari/semiotic/japanese_number_factorization.h"
#include "mecari/semiotic/japanese_number_verbalization.h"
#include "mecari/semiotic/japanese_numeric_spans.h"
#include "mecari/semiotic/japanese_semiotic_populator.h"
#include "mecari/semiotic/japanese_semiotic_type.h"
#include "mecari/span.h"
#include "subako_nlp/text_matchers/text_matchers.h"
#include "unicode/uchar.h"
#include "unicode/uscript.h"

namespace mecari {
namespace {

using ::subako_nlp::text_matchers::AnyOf;
using ::subako_nlp::text_matchers::CodePointIs;
using ::subako_nlp::text_matchers::Eq;
using ::subako_nlp::text_matchers::Seq;

static const auto kDateSeparator = AnyOf(Eq('/'), Eq('-'), Eq('.'));

enum class PossiblePart : std::uint_fast8_t {
  DAY = 1,
  MONTH = 1 << 1,
  YEAR = 1 << 2,
};
static const std::array<PossiblePart, 3> kParts = {
    {PossiblePart::DAY, PossiblePart::MONTH, PossiblePart::YEAR}};
static absl::string_view PossiblePartToString(PossiblePart part) {
  // clang-format off
  switch (part) {
    case PossiblePart::DAY: return "DAY";
    case PossiblePart::MONTH: return "MONTH";
    case PossiblePart::YEAR: return "YEAR";
    default: return "INVALID";
  }
  // clang-format on
}

struct PossibleParts {
  std::uint_fast8_t bits;
  void add(PossiblePart part) { bits |= static_cast<std::uint_fast8_t>(part); }
  bool has(PossiblePart part) const {
    return bits & static_cast<std::uint_fast8_t>(part);
  }

  std::string DebugString() const {
    std::string result;
    for (const auto part : kParts) {
      if (!has(part)) continue;
      absl::StrAppend(&result, result.empty() ? "" : " ",
                      PossiblePartToString(part));
    }
    return result;
  }
};

PossibleParts Analyze(const NumericSpan& numeric_span) {
  PossibleParts result = {0};
  if (numeric_span.digits.empty() || numeric_span.has_decimal_quantity()) {
    return result;
  }
  const auto& digits = numeric_span.digits;
  if (digits[0] == 0) {
    if (digits.size() == 2 && digits[1] != 0) {
      result.add(PossiblePart::DAY);
      result.add(PossiblePart::MONTH);
      result.add(PossiblePart::YEAR);
    }
  } else if (digits.size() < 5) {
    if (digits.size() >= 2) result.add(PossiblePart::YEAR);
    if (digits.size() <= 2) {
      if (numeric_span.as_int() <= 31) {
        result.add(PossiblePart::DAY);
        if (numeric_span.as_int() <= 12) {
          result.add(PossiblePart::MONTH);
        }
      }
    }
  }
  return result;
}

RegnalEra ParseRegnalEra(NumericSpan year, char32_t potential_regnal_era,
                         char32_t left_code_point) {
  if (year.digits.size() > 2) return RegnalEra::NONE;
  const RegnalEra regnal_era = ParseRegnalEraLatin(potential_regnal_era);
  if (regnal_era != RegnalEra::NONE) {
    if (u_isdigit(left_code_point) ||
        uscript_hasScript(left_code_point, USCRIPT_LATIN))
      return RegnalEra::NONE;
    return regnal_era;
  }
  return ParseRegnalEraJapanese(potential_regnal_era);
}

// Whether a sequence of numeric spans is a potential list of years,
// e.g. "1966、1970、1978".
bool IsYearLikeSequence(const NumericSpan& numeric_span) {
  if (numeric_span.group_separator != U'、' ||
      (numeric_span.digits.size() % 4) != 0 ||
      numeric_span.has_decimal_quantity() || numeric_span.has_kanji() ||
      numeric_span.is_decimal_part()) {
    return false;
  }
  for (size_t i = 0; i < numeric_span.digits.size(); i += 4) {
    if (numeric_span.digits[i] != 1 && numeric_span.digits[i] != 2) {
      return false;
    }
  }
  return true;
}

class DatePopulator : BasePopulator {
 public:
  using BasePopulator::BasePopulator;

  void Populate(absl::Span<const NumericSpan> numeric_spans) {
    PopulateThreePartDates(numeric_spans);
    PopulateTwoPartDates(numeric_spans);
    PopulateYearLists(numeric_spans);
  }

 private:
  void PopulateTwoPartDates(absl::Span<const NumericSpan> numeric_spans) {
    if (numeric_spans.size() < 2) return;
    for (int i = 0; i < numeric_spans.size() - 1; ++i) {
      const auto status =
          PopulateTwoPartDate(numeric_spans[i], numeric_spans[i + 1]);
      if (!status.ok()) LOG(ERROR) << status;
    }
  }

  void PopulateThreePartDates(absl::Span<const NumericSpan> numeric_spans) {
    if (numeric_spans.size() < 3) return;
    for (int i = 0; i < numeric_spans.size() - 2; ++i) {
      const auto status = PopulateThreePartDate(
          numeric_spans[i], numeric_spans[i + 1], numeric_spans[i + 2]);
      if (!status.ok()) LOG(ERROR) << status;
    }
  }

  void PopulateYearLists(absl::Span<const NumericSpan> numeric_spans) {
    for (const NumericSpan& numeric_span : numeric_spans) {
      if (!IsYearLikeSequence(numeric_span)) continue;
      const auto status = PopulateYearList(numeric_span);
      if (!status.ok()) LOG(ERROR) << status;
    }
  }

  absl::Status PopulateYearList(const NumericSpan& numeric_span) {
    std::vector<PronAndLexAccent> verbalization;
    const DigitsSpan digits = numeric_span.digits;
    for (size_t i = 0; i < digits.size(); i += 4) {
      ABSL_ASSIGN_OR_RETURN(
          (const absl::InlinedVector<PronAndLexAccent, kMaxCardinalDigits>
               year_verbalization),
          VerbalizeCardinalFromDigits(digits.subspan(i, 4), /*zero_rei=*/false,
                                      pron_type()));
      for (const PronAndLexAccent& part : year_verbalization) {
        verbalization.push_back(part);
      }
      if (i + 4 != digits.size()) {
        constexpr PronAndLexAccent kPause{"sil-s", PronAndLexAccent::kNoAccent};
        verbalization.push_back(kPause);
      }
    }
    AddOrUpdate(JapaneseSemioticType::YEARS_LIST, numeric_span.span,
                absl::MakeConstSpan(verbalization));
    return absl::OkStatus();
  }

  absl::Status PopulateTwoPartDate(const NumericSpan& first,
                                   const NumericSpan& second) {
    if (!AdjacentWithSeparator(first, second, kDateSeparator)) {
      return absl::OkStatus();
    }

    const absl::string_view separator =
        text_.utf8_slice(first.span.end, second.span.begin);
    const auto span = Span::Merge(first.span, second.span);
    if (!IsValidContext(span, separator)) return absl::OkStatus();

    const auto first_possible = Analyze(first);
    const auto second_possible = Analyze(second);
    if (first_possible.has(PossiblePart::MONTH) &&
        second_possible.has(PossiblePart::DAY)) {
      ABSL_RETURN_IF_ERROR(AddOrUpdate(
          JapaneseSemioticType::DATE_MD, span,
          VerbalizeMonthAndDay(first.as_int(), second.as_int(), pron_type()),
          ::absl::SourceLocation::current()));
    }
    if (first.digits.size() == 1 && second.digits.size() == 1) {
      // If both are single-digit, we only populate MONTH/DAY, a common
      // format in Japan.
      return absl::OkStatus();
    }

    if (first_possible.has(PossiblePart::DAY) &&
        second_possible.has(PossiblePart::MONTH)) {
      ABSL_RETURN_IF_ERROR(AddOrUpdate(
          JapaneseSemioticType::DATE_DM, span,
          VerbalizeMonthAndDay(second.as_int(), first.as_int(), pron_type()),
          ::absl::SourceLocation::current()));
    }
    if (first_possible.has(PossiblePart::MONTH) &&
        second_possible.has(PossiblePart::YEAR)) {
      ABSL_RETURN_IF_ERROR(AddOrUpdate(
          JapaneseSemioticType::DATE_MY, span,
          VerbalizeYearAndMonth(second.as_int(), first.as_int(), pron_type()),
          ::absl::SourceLocation::current()));
    }
    if (first_possible.has(PossiblePart::YEAR) && first.digits.size() > 2 &&
        second_possible.has(PossiblePart::MONTH)) {
      ABSL_RETURN_IF_ERROR(AddOrUpdate(
          JapaneseSemioticType::DATE_YM, span,
          VerbalizeYearAndMonth(first.as_int(), second.as_int(), pron_type()),
          ::absl::SourceLocation::current()));
    }
    return absl::OkStatus();
  }

  absl::Status PopulateThreePartDate(const NumericSpan& first,
                                     const NumericSpan& second,
                                     const NumericSpan& third) {
    if (!AdjacentWithSeparator(first, second, kDateSeparator)) {
      return absl::OkStatus();
    }
    const absl::string_view separator =
        text_.utf8_slice(first.span.end, second.span.begin);
    const auto span = Span::Merge(first.span, third.span);
    if (!AdjacentWithSeparator(second, third, Eq(separator)) ||
        !IsValidContext(span, separator)) {
      return absl::OkStatus();
    }

    const auto first_possible = Analyze(first);
    const auto second_possible = Analyze(second);
    const auto third_possible = Analyze(third);

    const char32_t potential_regnal_era = first.prev_code_point(text_);
    const int left_context_index = first.span.begin - 2;
    const char32_t regnal_era_left_code_point =
        left_context_index >= 0 ? text_.code_point(left_context_index) : '\0';
    const RegnalEra regnal_era =
        ParseRegnalEra(first, potential_regnal_era, regnal_era_left_code_point);

    // At least one of the parts should have more than 1 digit,
    // unless there is a regnal era which is a strong date indicator.
    if (regnal_era == RegnalEra::NONE && first.digits.size() <= 1 &&
        second.digits.size() <= 1 && third.digits.size() <= 1) {
      return absl::OkStatus();
    }

    if (regnal_era != RegnalEra::NONE &&
        second_possible.has(PossiblePart::MONTH) &&
        third_possible.has(PossiblePart::DAY) &&
        separator != absl::string_view("/")) {
      Span regnal_date_span;
      regnal_date_span.begin = first.span.begin - 1;
      regnal_date_span.begin_ws =
          FindLastPrecedingSpace(regnal_date_span.begin);
      regnal_date_span.end = third.span.end;
      ABSL_RETURN_IF_ERROR(AddOrUpdate(
          JapaneseSemioticType::DATE_RYMD, regnal_date_span,
          VerbalizeRegnalDate(regnal_era, first.as_int(), second.as_int(),
                              third.as_int(), pron_type()),
          ::absl::SourceLocation::current()));
    }
    if (first_possible.has(PossiblePart::YEAR) &&
        second_possible.has(PossiblePart::MONTH) &&
        third_possible.has(PossiblePart::DAY)) {
      ABSL_RETURN_IF_ERROR(
          AddOrUpdate(JapaneseSemioticType::DATE_YMD, span,
                      VerbalizeDate(first.as_int(), second.as_int(),
                                    third.as_int(), pron_type()),
                      ::absl::SourceLocation::current()));
    }
    if (first_possible.has(PossiblePart::DAY) &&
        second_possible.has(PossiblePart::MONTH) &&
        third_possible.has(PossiblePart::YEAR)) {
      ABSL_RETURN_IF_ERROR(
          AddOrUpdate(JapaneseSemioticType::DATE_DMY, span,
                      VerbalizeDate(third.as_int(), second.as_int(),
                                    first.as_int(), pron_type()),
                      ::absl::SourceLocation::current()));
    }
    if (first_possible.has(PossiblePart::MONTH) &&
        second_possible.has(PossiblePart::DAY) &&
        third_possible.has(PossiblePart::YEAR)) {
      ABSL_RETURN_IF_ERROR(
          AddOrUpdate(JapaneseSemioticType::DATE_MDY, span,
                      VerbalizeDate(third.as_int(), first.as_int(),
                                    second.as_int(), pron_type()),
                      ::absl::SourceLocation::current()));
    }
    return absl::OkStatus();
  }

  bool IsValidContext(const Span& span, absl::string_view separator) {
    static const auto kDigit = CodePointIs(absl::ascii_isdigit);
    const auto disallowed_separator = AnyOf(Eq(separator), Eq('/'), Eq(':'));
    return !MatchBefore(span.begin, Seq(kDigit, disallowed_separator)) &&
           !MatchFrom(span.end, Seq(disallowed_separator, kDigit));
  }

  template <typename Matcher>
  bool AdjacentWithSeparator(const NumericSpan& first,
                             const NumericSpan& second,
                             const Matcher& matcher) {
    const auto match_result = FindMatchFrom(first.span.end, matcher);
    return match_result.ok() && match_result.pos == second.span.begin;
  }
};  // namespace

}  // namespace

void PopulateDates(absl::Span<const NumericSpan> numeric_spans,
                   SemioticPopulator* semiotic_populator) {
  DatePopulator(semiotic_populator).Populate(numeric_spans);
}

}  // namespace mecari
