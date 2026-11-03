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

#include "mecari/semiotic/japanese_populate_money.h"

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <utility>

#include "absl/algorithm/container.h"
#include "absl/base/no_destructor.h"
#include "absl/container/inlined_vector.h"
#include "absl/log/log.h"
#include "absl/strings/ascii.h"
#include "absl/strings/string_view.h"
#include "absl/types/source_location.h"
#include "absl/types/span.h"
#include "mecari/char_category/char_category.h"
#include "mecari/char_category/char_category_enum.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/semiotic/japanese_base_populator.h"
#include "mecari/semiotic/japanese_monetary_data/japanese_monetary_data.h"
#include "mecari/semiotic/japanese_monetary_data/japanese_monetary_data.lite.fbs.h"
#include "mecari/semiotic/japanese_monetary_verbalization.h"
#include "mecari/semiotic/japanese_number_factorization.h"
#include "mecari/semiotic/japanese_number_verbalization.h"
#include "mecari/semiotic/japanese_numeric_spans.h"
#include "mecari/semiotic/japanese_semiotic_populator.h"
#include "mecari/semiotic/japanese_semiotic_type.h"
#include "mecari/span.h"
#include "mecari/text.h"
#include "subako_nlp/text_matchers/text_matchers.h"

namespace mecari {
namespace {

using ::subako_nlp::text_matchers::AnyOf;
using ::subako_nlp::text_matchers::Eq;
using ::subako_nlp::text_matchers::Opt;

static const auto kThousandMatcher =
    AnyOf(Eq("k"), Eq("THOUSAND"), Eq("Thousand"), Eq("thousand"));

static const auto kMillionMatcher =
    Seq(AnyOf(Eq("M"), Eq("m")), Opt(AnyOf(Eq("illion"), Eq("ILLION"))));

static const auto kBillionMatcher =
    Seq(AnyOf(Eq("B"), Eq("b")),
        Opt(AnyOf(Eq("n"), Eq("N"), Eq("illion"), Eq("ILLION"))));

static const auto kTrillionMatcher =
    Seq(AnyOf(Eq("T"), Eq("t")),
        Opt(AnyOf(Eq("n"), Eq("N"), Eq("rillion"), Eq("RILLION"))));

static const auto kRangeMarkerMatcher =
    Seq(Opt(Eq(' ')), AnyOf(Eq(U'-'), Eq(U'~'), Eq(U'〜')), Opt(Eq(' ')));

class MoneyPopulator : BasePopulator {
 public:
  MoneyPopulator(const JapaneseMonetaryData& monetary_data,
                 SemioticPopulator* populator)
      : BasePopulator(populator), data_(monetary_data) {}

  void Populate(absl::Span<const NumericSpan> numeric_spans) {
    if (numeric_spans.empty()) return;
    for (std::size_t i = 0; i < numeric_spans.size(); ++i) {
      if (numeric_spans[i].is_decimal_frac()) continue;
      const auto money_amount = MatchMoneyAmount(numeric_spans, i);
      if (const auto symbol_span_after = FindSymbolAfter(money_amount.span);
          symbol_span_after.has_value()) {
        PopulateOne(Span::Merge(money_amount.span, symbol_span_after->span),
                    money_amount, symbol_span_after->symbol_info);
      }
      if (const auto symbol_span_before = FindSymbolBefore(money_amount.span);
          symbol_span_before.has_value() &&
          !symbol_span_before->symbol_info.currency_info.eurozone_legacy()) {
        PopulateOne(Span::Merge(symbol_span_before->span, money_amount.span),
                    money_amount, symbol_span_before->symbol_info);

        // Match and populate range, such as $2-3.
        PopulateRange(numeric_spans, i, money_amount, *symbol_span_before);
      }
      if (!money_amount.frac_part.empty()) ++i;
    }
  }

 private:
  struct MoneyAmount {
    Span span;
    const Digits& int_part;
    const Digits& frac_part;
    absl::string_view quantity;
  };

  std::optional<MoneyAmount> MatchDecimalMoneyAmount(
      absl::Span<const NumericSpan> numeric_spans, std::size_t i) const {
    const NumericSpan& int_span = numeric_spans[i];
    if (!int_span.is_decimal_int) return std::nullopt;
    if (i == numeric_spans.size() - 1) {
      LOG(ERROR) << "Internal error: `decimal_int` not followed by a "
                    "`decimal_frac`:\n  "
                 << int_span.DebugString(TextSlice{text()}) << "\n  (end)";
      return std::nullopt;
    }
    const NumericSpan& frac_span = numeric_spans[i + 1];
    if (!frac_span.is_decimal_frac()) {
      LOG(ERROR) << "Internal error: `decimal_int` not followed by a "
                    "`decimal_frac`:\n  "
                 << int_span.DebugString(TextSlice{text()}) << "\n. "
                 << frac_span.DebugString(TextSlice{text()});
      return std::nullopt;
    }
    Span frac_span_with_quantity = frac_span.span;
    Span frac_digits_span = frac_span.span;
    frac_digits_span.end = frac_span.decimal_quantity_start;
    absl::string_view quantity;
    if (frac_span.has_decimal_quantity()) {
      quantity = text_.utf8_slice(frac_digits_span.end, frac_span.span.end);
    } else {
      quantity = MatchQuantity(&frac_span_with_quantity.end);
    }
    return MoneyAmount{Span::Merge(int_span.span, frac_span_with_quantity),
                       int_span.digits, frac_span.digits, quantity};
  }

  MoneyAmount MatchMoneyAmount(absl::Span<const NumericSpan> numeric_spans,
                               std::size_t i) const {
    if (const std::optional<MoneyAmount> decimal_money_amount =
            MatchDecimalMoneyAmount(numeric_spans, i);
        decimal_money_amount.has_value()) {
      return *decimal_money_amount;
    }
    const NumericSpan& int_span = numeric_spans[i];
    Span int_span_with_quantity = int_span.span;
    const absl::string_view quantity =
        MatchQuantity(&int_span_with_quantity.end);
    static const absl::NoDestructor<Digits> kEmptyDigits{};
    return MoneyAmount{int_span_with_quantity, int_span.digits, *kEmptyDigits,
                       quantity};
  }

  struct SymbolMatch {
    JapaneseMonetaryData::SymbolInfo symbol_info;
    Span span;
  };

  std::optional<SymbolMatch> FindSymbolBefore(Span span) const {
    if (span.begin_ws == 0) return std::nullopt;
    const absl::string_view suffix = text_.utf8_slice(0, span.begin_ws);
    auto sym = data_.LongestSymbolSuffix(suffix);
    if (!sym.has_value()) return std::nullopt;
    Span sym_span;
    sym_span.begin =
        text_.utf8_to_code_point_index(suffix.size() - sym->symbol.size());
    sym_span.begin_ws = FindLastPrecedingSpace(sym_span.begin);
    sym_span.end = span.begin_ws;
    if (sym_span.begin > 0 && !IsValidCurrencyBoundary(sym_span.begin - 1)) {
      return std::nullopt;
    }
    return SymbolMatch{std::move(sym).value(), std::move(sym_span)};
  }

  std::optional<SymbolMatch> FindSymbolAfter(Span span) const {
    if (span.end == len_) return std::nullopt;
    Span sym_span;
    sym_span.begin_ws = span.end;
    const absl::string_view prefix =
        absl::StripLeadingAsciiWhitespace(text_.utf8_slice(span.end));
    auto sym = data_.LongestSymbolPrefix(prefix);
    if (!sym.has_value()) return std::nullopt;
    const std::size_t utf8_begin = prefix.data() - text_.str().data();
    sym_span.begin = text_.utf8_to_code_point_index(utf8_begin);
    sym_span.end =
        text_.utf8_to_code_point_index(utf8_begin + sym->symbol.size());
    if (sym_span.end < len_ && !IsValidCurrencyBoundary(sym_span.end)) {
      return std::nullopt;
    }
    return SymbolMatch{std::move(sym).value(), std::move(sym_span)};
  }

  absl::string_view MatchQuantity(std::uint32_t* end) const {
    std::uint32_t pos = *end;
    while (pos < len_ && is_whitespace(pos)) ++pos;
    if (pos == len_) return "";
    absl::string_view quantity;
    if (const auto r = FindMatchFrom(pos, kThousandMatcher); r.ok()) {
      pos = r.pos;
      quantity = kQuantityThousand;
    } else if (const auto r = FindMatchFrom(pos, kMillionMatcher); r.ok()) {
      pos = r.pos;
      quantity = kQuantityMillion;
    } else if (const auto r = FindMatchFrom(pos, kBillionMatcher); r.ok()) {
      pos = r.pos;
      quantity = kQuantityBillion;
    } else if (const auto r = FindMatchFrom(pos, kTrillionMatcher); r.ok()) {
      pos = r.pos;
      quantity = kQuantityTrillion;
    } else {
      return "";
    }
    if (pos < len_ && !IsValidCurrencyBoundary(pos)) return "";
    *end = pos;
    return quantity;
  }

  bool IsValidCurrencyBoundary(std::size_t i) const {
    if (is_whitespace(i)) return true;
    const char cat = character_category(i);
    return cat != CharacterCategoryAsChar(U_Latin_L) &&
           cat != CharacterCategoryAsChar(U_Cyrillic_L) &&
           cat != CharacterCategoryAsChar(U_Greek_L);
  }

  struct VerbalizationOptions {
    JapaneseSemioticType semiotic_type;
    CurrencyUnitCountryVerbalizationType verbalization_type;
    bool allow_subunits;
  };

  absl::InlinedVector<VerbalizationOptions, 4> GetVerbalizationOptions(
      const MoneyAmount& money_amount,
      const JapaneseMonetaryData::SymbolInfo& symbol_info,
      bool allow_subunits = true) {
    absl::InlinedVector<VerbalizationOptions, 4> result;

    bool has_int_part = !IsEmptyOrAllZero(money_amount.int_part);
    const bool has_frac_part = !IsEmptyOrAllZero(money_amount.frac_part);
    if (!has_int_part && !has_frac_part) has_int_part = true;

    const bool has_subunits =
        allow_subunits && has_frac_part && money_amount.quantity.empty() &&
        GetAsSubunits(symbol_info.currency_info, money_amount.frac_part)
            .has_value();

    const bool has_unit_country_pron =
        symbol_info.currency_info.unit_pron_with_country() != nullptr;
    const bool has_subunit_country_pron =
        symbol_info.currency_info.subunit_pron_with_country() != nullptr;

    if (symbol_info.verbalization_type !=
            CurrencyUnitCountryVerbalizationType::WITH_COUNTRY ||
        !has_unit_country_pron) {
      if (has_subunits || !has_frac_part) {
        result.push_back(VerbalizationOptions{
            JapaneseSemioticType::MONEY,
            CurrencyUnitCountryVerbalizationType::WITHOUT_COUNTRY, true});
      }
      if (has_frac_part) {
        result.push_back(VerbalizationOptions{
            JapaneseSemioticType::MONEY_AS_DECIMAL,
            CurrencyUnitCountryVerbalizationType::WITHOUT_COUNTRY, false});
      }
    }

    if (symbol_info.verbalization_type !=
        CurrencyUnitCountryVerbalizationType::WITHOUT_COUNTRY) {
      if ((has_subunits &&
           (has_int_part ? has_unit_country_pron : has_subunit_country_pron)) ||
          (!has_frac_part && has_unit_country_pron)) {
        result.push_back(VerbalizationOptions{
            JapaneseSemioticType::MONEY_WITH_COUNTRY,
            CurrencyUnitCountryVerbalizationType::WITH_COUNTRY, true});
      }
      if (has_unit_country_pron && has_frac_part) {
        result.push_back(VerbalizationOptions{
            JapaneseSemioticType::MONEY_WITH_COUNTRY_AS_DECIMAL,
            CurrencyUnitCountryVerbalizationType::WITH_COUNTRY, false});
      }
    }
    return result;
  }

  void PopulateOne(Span span, const MoneyAmount& money_amount,
                   const JapaneseMonetaryData::SymbolInfo& symbol_info) {
    for (const auto& options :
         GetVerbalizationOptions(money_amount, symbol_info)) {
      const auto verbalization = VerbalizeMonetary(
          symbol_info.currency_info, options.verbalization_type,
          RemoveLeadingZeroes(money_amount.int_part), money_amount.frac_part,
          money_amount.quantity, options.allow_subunits,
          /*allow_non_country_standalone_subunits=*/true, pron_type());
      const auto status =
          AddOrUpdate(options.semiotic_type, span, verbalization,
                      ::absl::SourceLocation::current());
      if (!status.ok()) LOG(WARNING) << status.message();
    }
  }

  void PopulateRange(absl::Span<const NumericSpan> numeric_spans, std::size_t i,
                     MoneyAmount range_begin_amount,
                     const SymbolMatch& symbol_span_before) {
    if (range_begin_amount.span.end == len_) return;
    const std::size_t next_i =
        range_begin_amount.frac_part.empty() ? i + 1 : i + 2;
    if (next_i >= numeric_spans.size()) return;

    const auto range_sym_match =
        FindMatchFrom(range_begin_amount.span.end, kRangeMarkerMatcher);
    if (!range_sym_match.ok()) return;
    if (numeric_spans[next_i].span.begin != range_sym_match.pos) return;

    const auto range_end_amount = MatchMoneyAmount(numeric_spans, next_i);
    const auto range_span =
        Span::Merge(symbol_span_before.span, range_end_amount.span);

    // E.g. $3-4M
    if (!range_end_amount.quantity.empty() &&
        range_begin_amount.quantity.empty())
      range_begin_amount.quantity = range_end_amount.quantity;

    auto range_begin_verbalization_statusor = VerbalizeDecimalFromDigits(
        range_begin_amount.int_part, range_begin_amount.frac_part,
        range_begin_amount.quantity, /*omit_nil_frac_part=*/false,
        /*omit_trailing_frac_part_zeroes=*/false, pron_type());
    if (!range_begin_verbalization_statusor.ok()) {
      // Get a detailed error message by calling AddOrUpdate with a non-OK
      // StatusOr.
      const auto status = AddOrUpdate(JapaneseSemioticType::MONEY, range_span,
                                      range_begin_verbalization_statusor,
                                      ::absl::SourceLocation::current());
      LOG(WARNING) << status.message();
      return;
    }
    const auto range_begin_verbalization =
        std::move(range_begin_verbalization_statusor).value();

    constexpr std::size_t kInlineParts =
        kMaxCardinalDigits + kMonetaryVerbalizationInlineParts + 1;
    absl::InlinedVector<PronAndLexAccent, kInlineParts> verbalization;

    for (const auto& options : GetVerbalizationOptions(
             range_end_amount, symbol_span_before.symbol_info,
             /*allow_subunits=*/false)) {
      verbalization.clear();
      absl::c_copy(range_begin_verbalization,
                   std::back_inserter(verbalization));

      constexpr PronAndLexAccent kRangeFrom = {"から", 0};
      verbalization.push_back(kRangeFrom);

      const auto range_end_verbalization = VerbalizeMonetary(
          symbol_span_before.symbol_info.currency_info,
          options.verbalization_type,
          RemoveLeadingZeroes(range_end_amount.int_part),
          range_end_amount.frac_part, range_end_amount.quantity,
          options.allow_subunits,
          /*allow_non_country_standalone_subunits=*/true, pron_type());
      if (range_end_verbalization.ok()) {
        absl::c_copy(range_end_verbalization.value(),
                     std::back_inserter(verbalization));
        AddOrUpdate(options.semiotic_type, range_span,
                    absl::MakeSpan(verbalization));
      } else {
        // Get a detailed error message by calling AddOrUpdate with a non-OK
        // StatusOr.
        const auto status = AddOrUpdate(options.semiotic_type, range_span,
                                        range_end_verbalization,
                                        ::absl::SourceLocation::current());
        LOG(WARNING) << status.message();
      }
    }
  }

  const JapaneseMonetaryData& data_;
};

}  // namespace

void PopulateMoney(const JapaneseMonetaryData& monetary_data,
                   absl::Span<const NumericSpan> numeric_spans,
                   SemioticPopulator* semiotic_populator) {
  MoneyPopulator(monetary_data, semiotic_populator).Populate(numeric_spans);
}

}  // namespace mecari
