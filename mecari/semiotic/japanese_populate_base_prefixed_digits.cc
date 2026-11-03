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

#include "mecari/semiotic/japanese_populate_base_prefixed_digits.h"

#include <cstddef>
#include <cstdint>
#include <utility>

#include "absl/container/inlined_vector.h"
#include "absl/log/log.h"
#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/semiotic/japanese_base_populator.h"
#include "mecari/semiotic/japanese_base_prefixed_digits_verbalization.h"
#include "mecari/semiotic/japanese_numeric_spans.h"
#include "mecari/semiotic/japanese_semiotic_populator.h"
#include "mecari/semiotic/japanese_semiotic_type.h"
#include "mecari/span.h"
#include "subako_nlp/text_matchers/text_matchers.h"

namespace mecari {
namespace {

using ::subako_nlp::text_matchers::AnyOf;
using ::subako_nlp::text_matchers::CodePointIs;
using ::subako_nlp::text_matchers::Eq;
using ::subako_nlp::text_matchers::MatchResult;
using ::subako_nlp::text_matchers::Plus;
using ::subako_nlp::text_matchers::Seq;

static const auto kBinaryDigits =
    Seq(Eq(U'b'), Plus(AnyOf(Eq(U'0'), Eq(U'1'))));
static const auto kOctalDigits =
    Seq(Eq(U'o'),
        Plus(CodePointIs([](char32_t c) { return c >= U'0' && c < U'8'; })));
static const auto kHexadeciamlDigits =
    Seq(Eq(U'x'), Plus(CodePointIs([](char32_t c) {
          return (c >= U'0' && c <= U'9') || (c >= U'a' && c <= U'f') ||
                 (c >= U'A' && c <= U'F');
        })));

bool IsArabicZero(const NumericSpan& span) {
  return span.digits.size() == 1 && span.digits[0] == 0 &&
         !span.has_kanji_digit && !span.is_decimal_part();
}

class BasePrefixedDigitsPopulator : BasePopulator {
 public:
  using BasePopulator::BasePopulator;

  void Populate(absl::Span<const NumericSpan> numeric_spans) {
    if (numeric_spans.empty()) return;
    for (size_t i = 0; i < numeric_spans.size() - 1; ++i) {
      const NumericSpan& span = numeric_spans[i];
      if (!IsValidBegin(span)) continue;
      PopulateBaseBelow10Match(kBinaryDigits, VerbalizeBasePrefixedBinaryDigits,
                               span, numeric_spans[i + 1]);
      PopulateBaseBelow10Match(kOctalDigits, VerbalizeBasePrefixedOctalDigits,
                               span, numeric_spans[i + 1]);
      PopulateBase16Match(span);
    }
    if (IsValidBegin(numeric_spans.back()))
      PopulateBase16Match(numeric_spans.back());
  }

 private:
  template <typename Matcher, typename VerbalizeFn>
  void PopulateBaseBelow10Match(const Matcher& matcher,
                                VerbalizeFn&& verbalize_fn,
                                const NumericSpan& span,
                                const NumericSpan& next_span) {
    if (next_span.span.begin != span.span.end + 1) return;
    const MatchResult match = FindMatchFrom(span.span.end, matcher);
    if (!IsValidMatch(match) || next_span.span.end != match.pos) return;

    absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxBasePrefixedWords>>
        verbalized = verbalize_fn(next_span.digits, pron_type());
    if (!verbalized.ok()) {
      LOG(WARNING) << "Base-prefixed digits verbalization failed with "
                   << verbalized.status() << " for "
                   << text_.utf8_slice(span.span.begin, match.pos);
      return;
    }
    AddOrUpdate(JapaneseSemioticType::BASE_PREFIXED_DIGITS,
                Span::Merge(span.span, next_span.span), std::move(*verbalized));
  }

  void PopulateBase16Match(const NumericSpan& span) {
    const MatchResult match = FindMatchFrom(span.span.end, kHexadeciamlDigits);
    if (!IsValidMatch(match)) return;
    absl::string_view digits = text_.utf8_slice(span.span.end + 1, match.pos);
    absl::StatusOr<absl::InlinedVector<PronAndLexAccent, kMaxBasePrefixedWords>>
        verbalized =
            VerbalizeBasePrefixedHexadecimalDigits(digits, pron_type());
    if (!verbalized.ok()) {
      LOG(WARNING) << "Base-prefixed digits verbalization failed with "
                   << verbalized.status() << " for "
                   << text_.utf8_slice(span.span.begin, match.pos);
      return;
    }
    AddOrUpdate(JapaneseSemioticType::BASE_PREFIXED_DIGITS,
                Span{.begin_ws = span.span.begin_ws,
                     .begin = span.span.begin,
                     .end = static_cast<uint32_t>(match.pos)},
                std::move(*verbalized));
  }

  bool IsValidBegin(const NumericSpan& span) {
    if (!IsArabicZero(span)) return false;
    if (span.span.begin_ws == 0 || span.span.begin_ws != span.span.begin)
      return true;
    const char32_t c = text_.code_point(span.span.begin - 1);
    return c > U'\xFF' || !absl::ascii_isalnum(static_cast<unsigned char>(c));
  }

  bool IsValidMatch(MatchResult match) {
    if (!match.ok()) return false;
    if (match.pos == text_.size()) return true;
    const char32_t c = text_.code_point(match.pos);
    return c > U'\xFF' || !absl::ascii_isalnum(static_cast<unsigned char>(c));
  }
};

}  // namespace

void PopulateBasePrefixedDigits(absl::Span<const NumericSpan> numeric_spans,
                                SemioticPopulator* semiotic_populator) {
  BasePrefixedDigitsPopulator(semiotic_populator).Populate(numeric_spans);
}

}  // namespace mecari
