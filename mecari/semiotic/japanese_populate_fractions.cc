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

#include "mecari/semiotic/japanese_populate_fractions.h"

#include <optional>

#include "absl/log/log.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/semiotic/japanese_base_populator.h"
#include "mecari/semiotic/japanese_fraction_verbalization.h"
#include "mecari/semiotic/japanese_number_verbalization.h"
#include "mecari/semiotic/japanese_numeric_spans.h"
#include "mecari/semiotic/japanese_semiotic_populator.h"
#include "mecari/semiotic/japanese_semiotic_type.h"
#include "mecari/semiotic/vulgar_fraction_data.h"
#include "mecari/span.h"
#include "subako_nlp/text_matchers/text_matchers.h"

namespace mecari {

namespace {

using ::subako_nlp::text_matchers::AnyOf;
using ::subako_nlp::text_matchers::Eq;
using ::subako_nlp::text_matchers::Seq;

static const auto kFractionSeparator =
    AnyOf(Eq('/'), Eq(U'\x2044' /* FRACTION SLASH */));

struct VulgarFractionSpan {
  VulgarFractionValue vulgar_value;
  int vulgar_index;
  const NumericSpan* int_part;
};

class FractionPopulator : BasePopulator {
 public:
  using BasePopulator::BasePopulator;

  void Populate(absl::Span<const NumericSpan> numeric_spans) {
    PopulateVulgarFractions(numeric_spans);
    PopulateNonVulgarFractions(numeric_spans);
  }

 private:
  std::optional<VulgarFractionSpan> FindNextVulgarFraction(int from) {
    for (int i = from; i < len_; ++i) {
      const absl::string_view code_point = text_.utf8_code_point(i);
      auto vulgar_opt = GetVulgarFractionValue(code_point);
      if (vulgar_opt.has_value()) {
        return VulgarFractionSpan{vulgar_opt.value(), i,
                                  /*int_part=*/nullptr};
      }
    }
    return std::nullopt;
  }

  void PopulateVulgarFractions(absl::Span<const NumericSpan> numeric_spans) {
    int cur_span = 0;
    int next_frac_from = 0;
    for (std::optional<VulgarFractionSpan> frac_opt;
         (frac_opt = FindNextVulgarFraction(next_frac_from)).has_value();) {
      auto frac = frac_opt.value();
      next_frac_from = frac.vulgar_index + 1;

      for (; cur_span < numeric_spans.size(); ++cur_span) {
        const auto& num_span = numeric_spans[cur_span];
        if (num_span.span.end > frac.vulgar_index) break;
        if (IsValidIntPart(num_span, frac.vulgar_index)) {
          frac.int_part = &num_span;
          break;
        }
      }

      Span span;
      span.end = frac.vulgar_index + 1;
      if (frac.int_part != nullptr) {
        span.begin = frac.int_part->span.begin;
        span.begin_ws = frac.int_part->span.begin_ws;
      } else {
        span.begin = frac.vulgar_index;
        span.begin_ws = FindLastPrecedingSpace(span.begin);
      }
      const auto status_or = VerbalizeFraction(
          frac.int_part == nullptr ? Digits() : frac.int_part->digits,
          {frac.vulgar_value.numerator},
          frac.vulgar_value.denominator == 10
              ? Digits{1, 0}
              : Digits{frac.vulgar_value.denominator},
          pron_type());
      if (status_or.ok()) {
        AddOrUpdate(JapaneseSemioticType::FRACTION, span, status_or.value());
      } else {
        LOG(WARNING) << "Fraction verbalization failed for: "
                     << text_.utf8_slice(span.begin, span.end);
      }
    }
  }

  void PopulateNonVulgarFractions(absl::Span<const NumericSpan> numeric_spans) {
    if (numeric_spans.empty()) return;
    for (int i = 0; i < numeric_spans.size() - 1; ++i) {
      const NumericSpan* int_part = nullptr;
      const NumericSpan* numerator = nullptr;
      const NumericSpan* denominator = nullptr;
      Span span;
      if (i < numeric_spans.size() - 2 &&
          IsValidIntPart(numeric_spans[i], numeric_spans[i + 1].span.begin) &&
          IsValidNumeratorDenominator(numeric_spans[i + 1],
                                      numeric_spans[i + 2])) {
        int_part = &numeric_spans[i];
        numerator = &numeric_spans[i + 1];
        denominator = &numeric_spans[i + 2];
        span = Span::Merge(numeric_spans[i].span, numeric_spans[i + 2].span);
        i += 2;
      } else if (IsValidNumeratorDenominator(numeric_spans[i],
                                             numeric_spans[i + 1])) {
        numerator = &numeric_spans[i];
        denominator = &numeric_spans[i + 1];
        span = Span::Merge(numeric_spans[i].span, numeric_spans[i + 1].span);
        ++i;
      } else {
        continue;
      }
      auto status_or = VerbalizeFraction(
          int_part != nullptr ? int_part->digits : Digits{}, numerator->digits,
          denominator->digits, pron_type());
      if (status_or.ok()) {
        AddOrUpdate(JapaneseSemioticType::FRACTION, span, status_or.value());
      } else {
        LOG(WARNING) << "Fraction verbalization failed for: "
                     << text_.utf8_slice(span.begin, span.end);
      }
    }
  }

  bool IsValidIntPart(const NumericSpan& num_span, int frac_begin) {
    if (!num_span.is_arabic_cardinal()) return false;
    const auto& span = num_span.span;
    return FindMatchFrom(span.end, Opt(Eq(' '))).pos == frac_begin &&
           !MatchBefore(span.begin, kFractionSeparator);
  }

  bool IsValidNumeratorDenominator(const NumericSpan& numerator,
                                   const NumericSpan& denominator) {
    if (!numerator.is_arabic_cardinal() || !denominator.is_arabic_cardinal()) {
      return false;
    }

    // We allow "2 / 3" and "2/3", but not: "2 /3", "2/ 3".
    if (FindMatchFrom(numerator.span.end,
                      AnyOf(kFractionSeparator,
                            Seq(Eq(' '), kFractionSeparator, Eq(' '))))
            .pos != denominator.span.begin) {
      return false;
    }

    // Must not be preceded or followed by a fraction separator.
    return !MatchBefore(numerator.span.begin_ws, kFractionSeparator) &&
           !MatchFrom(denominator.span.end,
                      Seq(Opt(Eq(' ')), kFractionSeparator));
  }
};

}  // namespace

void PopulateFractions(absl::Span<const NumericSpan> numeric_spans,
                       SemioticPopulator* semiotic_populator) {
  FractionPopulator(semiotic_populator).Populate(numeric_spans);
}

}  // namespace mecari
