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

#include "mecari/semiotic/japanese_populate_times.h"

#include <iterator>
#include <optional>

#include "absl/algorithm/container.h"
#include "absl/container/inlined_vector.h"
#include "absl/strings/ascii.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/char_category/char_category.h"
#include "mecari/char_category/char_category_enum.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/semiotic/japanese_ascii_verbalization.h"
#include "mecari/semiotic/japanese_base_populator.h"
#include "mecari/semiotic/japanese_numeric_spans.h"
#include "mecari/semiotic/japanese_semiotic_populator.h"
#include "mecari/semiotic/japanese_semiotic_type.h"
#include "mecari/semiotic/japanese_time_verbalization.h"
#include "mecari/semiotic/time_zone_data/time_zone_data.h"
#include "mecari/span.h"
#include "subako_nlp/text_matchers/text_matchers.h"
#include "subako_nlp/text_matchers/text_matchers_unicode.h"
#include "unicode/uscript.h"

namespace mecari {

namespace {

using ::subako_nlp::text_matchers::AnyOf;
using ::subako_nlp::text_matchers::Eq;
using ::subako_nlp::text_matchers::HasScript;
using ::subako_nlp::text_matchers::Not;
using ::subako_nlp::text_matchers::Opt;
using ::subako_nlp::text_matchers::Peek;
using ::subako_nlp::text_matchers::Seq;
using ::subako_nlp::text_matchers::Star;

static const auto kLatinPM =
    AnyOf(Seq(Eq('p'), Opt(Eq('.')), Opt(Eq(' ')), Eq('m'), Opt(Eq('.'))),
          Seq(Eq('P'), Opt(Eq('.')), Opt(Eq(' ')), Eq('M'), Opt(Eq('.'))));
static const auto kLatinAM =
    AnyOf(Seq(Eq('a'), Opt(Eq('.')), Opt(Eq(' ')), Eq('m'), Opt(Eq('.'))),
          Seq(Eq('A'), Opt(Eq('.')), Opt(Eq(' ')), Eq('M'), Opt(Eq('.'))));

class TimesPopulator : BasePopulator {
 public:
  TimesPopulator(const TimeZoneData* tz_data,
                 SemioticPopulator* semiotic_populator)
      : BasePopulator(semiotic_populator), tz_data_(tz_data) {}

  void Populate(absl::Span<const NumericSpan> numeric_spans) {
    for (int i = 1; i < numeric_spans.size(); ++i) {
      const auto& hours_span = numeric_spans[i - 1];
      const auto& minutes_span = numeric_spans[i];
      if (!AreTimeOfDaySpans(hours_span, minutes_span)) continue;
      const int hours = hours_span.as_int();
      const int minutes = minutes_span.as_int();

      // In Japanese, time is often listed beyond 24h, most commonly in time
      // ranges. E.g. 20:00 - 30:00 mean 8pm - 6am.
      if (hours > kMaxTimeHour || minutes >= 60) continue;

      Span span = Span::Merge(hours_span.span, minutes_span.span);

      // Optionally followed by seconds:
      std::optional<int> seconds;
      if (i + 1 < numeric_spans.size() &&
          AreAdjacentWithSeparator(minutes_span.span, numeric_spans[i + 1].span,
                                   U':', U'.') &&
          !numeric_spans[i + 1].has_kanji()) {
        const auto& seconds_span = numeric_spans[i + 1];
        if (seconds_span.digits.size() > 2) continue;
        seconds = seconds_span.as_int();
        if (*seconds > 60) continue;
        span = Span::Merge(span, seconds_span.span);
      }

      const auto latin_am_prefix =
          FindMatchBefore(hours_span.span.begin_ws,
                          Seq(Peek(Not(HasScript(USCRIPT_LATIN))), kLatinAM));
      const auto latin_pm_prefix =
          FindMatchBefore(hours_span.span.begin_ws,
                          Seq(Peek(Not(HasScript(USCRIPT_LATIN))), kLatinPM));
      const auto latin_am_suffix = FindMatchFrom(
          minutes_span.span.end,
          Seq(Star(Eq(' ')), kLatinAM, Peek(Not(HasScript(USCRIPT_LATIN)))));
      const auto latin_pm_suffix = FindMatchFrom(
          minutes_span.span.end,
          Seq(Star(Eq(' ')), kLatinPM, Peek(Not(HasScript(USCRIPT_LATIN)))));

      if (latin_am_prefix.ok()) {
        span.begin = latin_am_prefix.pos;
        span.begin_ws = FindLastPrecedingSpace(span.begin);
      } else if (latin_pm_prefix.ok()) {
        span.begin = latin_pm_prefix.pos;
        span.begin_ws = FindLastPrecedingSpace(span.begin);
      } else if (latin_am_suffix.ok()) {
        span.end = latin_am_suffix.pos;
      } else if (latin_pm_suffix.ok()) {
        span.end = latin_pm_suffix.pos;
      }

      const bool has_am_pm_affix = latin_am_prefix.ok() ||
                                   latin_pm_prefix.ok() ||
                                   latin_am_suffix.ok() || latin_pm_suffix.ok();

      std::optional<TimeZoneData::Match> tz_match;
      if (!has_am_pm_affix && tz_data_ != nullptr && span.end != len_) {
        absl::string_view suffix =
            absl::StripLeadingAsciiWhitespace(text_.utf8_slice(span.end, len_));
        tz_match = tz_data_->MatchPrefix(suffix);
        if (tz_match.has_value()) {
          span.end = text_.utf8_to_code_point_index(tz_match->matched.data() -
                                                    text_.str().data() +
                                                    tz_match->matched.size());
        }
      }

      // Only add 24h and possibly time zone verbalization if there is no
      // explicit AM/PM prefix/suffix.
      if (!has_am_pm_affix) {
        absl::InlinedVector<PronAndLexAccent, 20> verbalization;

        // Prepend timezone if we have a verbalization for it.
        // Otherwise, appends timezone name as LSEQ instead (below).
        bool has_tz_verbalization = false;
        if (tz_match.has_value()) {
          const auto tz_verbalization =
              TimeZoneData::GetJapaneseVerbalization(tz_match->entry);
          has_tz_verbalization = !tz_verbalization.empty();
          absl::c_copy(tz_verbalization, std::back_inserter(verbalization));
          if (tz_match->utc_offset.has_value()) {
            const auto utc_offset_verbalization =
                VerbalizeUtcOffset(*tz_match->utc_offset, pron_type());
            if (utc_offset_verbalization.ok()) {
              absl::c_copy(*utc_offset_verbalization,
                           std::back_inserter(verbalization));
            }
          }
        }

        const auto time_verbalization =
            VerbalizeTime(hours, minutes, seconds,
                          TimeVerbalizationStyle::TWENTY_FOUR, pron_type());
        if (time_verbalization.ok()) {
          absl::c_copy(*time_verbalization, std::back_inserter(verbalization));

          if (tz_match.has_value() && !has_tz_verbalization) {
            absl::c_copy(VerbalizeAsciiLetters(tz_match->symbol),
                         std::back_inserter(verbalization));
          }

          AddOrUpdate(JapaneseSemioticType::TIME_OF_DAY_24, span,
                      verbalization);
        }
      }

      // Only add 12h verbalization if there is no explicit Japanese AM/PM
      // prefix and no time zone.
      if (!PrecededByJapaneseTimeOfDayPeriod(hours_span.span.begin_ws) &&
          !tz_match.has_value()) {
        const auto verbalization = VerbalizeTime(
            ((latin_pm_prefix.ok() || latin_pm_suffix.ok()) && hours < 12)
                ? hours + 12
                : hours,
            minutes, seconds, TimeVerbalizationStyle::TWELVE, pron_type());
        if (verbalization.ok()) {
          AddOrUpdate(JapaneseSemioticType::TIME_OF_DAY_12, span,
                      *verbalization);
        }
      }

      // Skip all but one number span here, and the loop post-increment will
      // skip the last one.
      ++i;
      if (seconds.has_value()) ++i;
    }
  }

 private:
  bool PrecededByJapaneseTimeOfDayPeriod(int pos) const {
    return MatchBefore(pos, AnyOf(Eq(kPeriodAM.pron), Eq(kPeriodPM.pron)));
  }

  bool AreTimeOfDaySpans(const NumericSpan& hours_span,
                         const NumericSpan& minutes_span) const {
    return !hours_span.has_kanji() && !minutes_span.has_kanji() &&
           AreAdjacentWithSeparator(hours_span.span, minutes_span.span, U':') &&
           // Can be preceded by : but not \d:
           !(hours_span.prev_code_point(text_) == U':' &&
             hours_span.span.begin >= 2 &&
             character_category(hours_span.span.begin - 2) ==
                 CharacterCategoryAsChar(U_General_Nd)) &&

           hours_span.digits.size() <= 2 && minutes_span.digits.size() == 2;
  }

  bool AreAdjacentWithSeparator(const Span& a, const Span& b,
                                char32_t separator) const {
    return a.end + 1 == b.begin && text_.code_point(a.end) == separator;
  }

  bool AreAdjacentWithSeparator(const Span& a, const Span& b,
                                char32_t separator,
                                char32_t alt_separator) const {
    if (a.end + 1 != b.begin) return false;
    const char32_t cp = text_.code_point(a.end);
    return cp == separator || cp == alt_separator;
  }

  const TimeZoneData* tz_data_;
};

}  // namespace

void PopulateTimes(const TimeZoneData* tz_data,
                   absl::Span<const NumericSpan> numeric_spans,
                   SemioticPopulator* semiotic_populator) {
  TimesPopulator(tz_data, semiotic_populator).Populate(numeric_spans);
}

}  // namespace mecari
