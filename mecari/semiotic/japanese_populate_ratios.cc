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

#include "mecari/semiotic/japanese_populate_ratios.h"

#include <cstddef>
#include <utility>

#include "absl/log/log.h"
#include "absl/types/span.h"
#include "mecari/semiotic/japanese_base_populator.h"
#include "mecari/semiotic/japanese_numeric_spans.h"
#include "mecari/semiotic/japanese_ratio_verbalization.h"
#include "mecari/semiotic/japanese_semiotic_populator.h"
#include "mecari/semiotic/japanese_semiotic_type.h"
#include "mecari/span.h"
#include "subako_nlp/text_matchers/text_matchers.h"
#include "subako_nlp/text_matchers/text_matchers_unicode.h"
#include "unicode/uchar.h"

namespace mecari {

namespace {

using ::subako_nlp::text_matchers::AnyOf;
using ::subako_nlp::text_matchers::Eq;
using ::subako_nlp::text_matchers::HasGeneralCategoryMask;
using ::subako_nlp::text_matchers::Seq;

static const auto kRatioSeparator =
    AnyOf(Eq(':'), Eq(U'∶' /* U+2236 RATIO */), Eq('-'));

class RatioPopulator : BasePopulator {
 public:
  using BasePopulator::BasePopulator;

  void Populate(absl::Span<const NumericSpan> numeric_spans) {
    if (numeric_spans.empty()) return;
    for (std::size_t i = 0; i < numeric_spans.size() - 1; ++i) {
      if (!IsValidNumeratorDenominator(numeric_spans[i], numeric_spans[i + 1]))
        continue;

      const auto* numerator = &numeric_spans[i];
      const auto* denominator = &numeric_spans[i + 1];
      const auto span =
          Span::Merge(numeric_spans[i].span, numeric_spans[i + 1].span);
      ++i;
      auto status_or =
          VerbalizeRatio(numerator->digits, denominator->digits, pron_type());
      if (status_or.ok()) {
        AddOrUpdate(JapaneseSemioticType::RATIO, span,
                    std::move(status_or).value());
      } else {
        LOG(WARNING) << "Fraction verbalization failed for: "
                     << text_.utf8_slice(span.begin, span.end);
      }
    }
  }

 private:
  bool IsValidNumeratorDenominator(const NumericSpan& numerator,
                                   const NumericSpan& denominator) {
    if (!numerator.is_arabic_cardinal() || !denominator.is_arabic_cardinal()) {
      return false;
    }

    // We allow "2 : 3" and "2:3", but not: "2 :3", "2: 3".
    if (FindMatchFrom(
            numerator.span.end,
            AnyOf(kRatioSeparator, Seq(Eq(' '), kRatioSeparator, Eq(' '))))
            .pos != denominator.span.begin) {
      return false;
    }

    // Must not be preceded or followed by another ratio separator.
    // Must not be followed by ".<number>".
    return !MatchBefore(numerator.span.begin_ws, kRatioSeparator) &&
           !MatchFrom(
               denominator.span.end,
               Seq(Opt(Eq(' ')),
                   AnyOf(kRatioSeparator,
                         Seq(Eq('.'), HasGeneralCategoryMask(U_GC_N_MASK)))));
  }
};

}  // namespace

void PopulateRatios(absl::Span<const NumericSpan> numeric_spans,
                    SemioticPopulator* semiotic_populator) {
  RatioPopulator(semiotic_populator).Populate(numeric_spans);
}

}  // namespace mecari
