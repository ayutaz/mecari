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

#include "mecari/pron_converter/pron_converter.h"

#include <climits>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/base/no_destructor.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_replace.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "gloop/util/gtl/flat_set.h"
#include "mecari/foreign_script/romaji_to_hiragana_pron.h"
#include "mecari/japanese_util.h"
#include "mecari/pron_converter/pron_aligner.h"
#include "mecari/pron_converter/pron_aligner_data.h"
#include "mecari/pron_converter/pron_exceptions.h"
#include "re2/re2.h"
#include "subako_nlp/unicode/utf8_decode.h"

namespace mecari::japanese_pron_converter {
namespace {
using ::subako_nlp::DecodeUtf8;
using ::subako_nlp::FirstUtf8CodePointLen;

// The code in this file classifies mora + vowel into 5 groups:
//
// Group 0: Any of あかさたなはまやらわがざだばぱぁゃゎ followed by あ.
// Group 1: Any of いきしちにひみりぎじぢびぴぃ followed by い.
// Group 2: Any of うくすつぬふむゆるゔぐずづぶぷぅゅ followed by う.
// Group 3: Any of えけせてねへめれげぜでべぺぇ followed by い or え.
// Group 4: Any of おこそとのほもよろをごぞどぼぽぉょ followed by う or お.
//
// Only groups 2 and 4 are allowed for Tenji elongation.
// Moreover, in group 4, only the う suffix is allowed.
constexpr auto kTenjiLongVowelTypes = gtl::fixed_flat_set_of<int>({2, 4});

}  // namespace

std::string ToPron(absl::string_view reading,
                   const ToPronConversionOptions& options) {
  std::string output = japanese_util::ToHiragana(reading);
  absl::StrReplaceAll(
      {
          {"ヷ", "わ"},
          {"ゐ", "い"},
          {"ヰ", "い"},
          {"ヸ", "い"},
          {"ゑ", "え"},
          {"ヱ", "え"},
          {"ヹ", "え"},
      },
      &output);
  switch (options.mode) {
    case ToPronConversionOptions::kForHyojungoTts:
      absl::StrReplaceAll(
          {
              {"づ", "ず"},
              {"ぢ", "じ"},
              {"ヲ", "お"},
              {"を", "お"},
              {"ヺ", "お"},
          },
          &output);
      break;
    case ToPronConversionOptions::kForTenji:
      absl::StrReplaceAll(
          {
              {"ヺ", "を"},
          },
          &output);
      break;
  }
  static const LazyRE2 kLongVowelRe[] = {
      {"([あかさたなはまやらわがざだばぱぁゃゎ])あ"},
      {"([いきしちにひみりぎじぢびぴぃ])い"},
      {"([うくすつぬふむゆるゔぐずづぶぷぅゅ])う"},
      {"([えけせてねへめれげぜでべぺぇ])[いえ]"},
      {"([おこそとのほもよろをごぞどぼぽぉょ])[うお]"}};
  for (int j = 0; j < 5; ++j) {
    if (options.mode == ToPronConversionOptions::kForTenji &&
        !kTenjiLongVowelTypes.contains(j)) {
      continue;
    }
    static const LazyRE2 kLongVowelReType4ForTenji = {
        "([おこそとのほもよろをごぞどぼぽぉょ])う"};
    RE2::GlobalReplace(
        &output,
        j == 4 && options.mode == ToPronConversionOptions::kForTenji
            ? *kLongVowelReType4ForTenji
            : *kLongVowelRe[j],
        "\\1ー");
  }

  return output;
}

namespace {

std::string ToPronInternal(
    const japanese_pron_aligner::PronAlignerData& pron_aligner_data,
    absl::string_view surface, absl::string_view reading,
    const ToPronConversionOptions& options) {
  if (surface.empty()) return ToPron(reading, options);

  // Some heuristic rules.
  if ((surface == "いう" || surface == "言う" || surface == "云う") &&
      (reading == "ゆう" || reading == "ゆー")) {
    return "いう";
  } else if (surface == "は" && reading == "は") {
    return "わ";
  } else if (surface == "を" && reading == "を") {
    return "お";
  } else if (surface == "へ" && reading == "へ") {
    return "え";
  }

  static const LazyRE2 kLongVowelSuffix[5] = {
      {"[あかさたなはまやらわがざだばぱぁゃゎ]$"},
      {"[いきしちにひみりぎじぢびぴぃ]$"},
      {"[うくすつぬふむゆるゔぐずづぶぷぅゅ]$"},
      {"[えけせてねへめれげぜでべぺぇ]$"},
      {"[おこそとのほもよろをごぞどぼぽぉょ]$"}};

  static const absl::NoDestructor<
      const std::vector<std::vector<absl::string_view>>>
      kOriginalVowel({{"あ"}, {"い"}, {"う"}, {"い", "え"}, {"う", "お"}});
  static const absl::NoDestructor<std::vector<absl::string_view>>
      kTenjiOriginalVowelType4({"う"});

  static const LazyRE2 kVowelRe = {"^(あ|い|う|え|お|ア|イ|ウ|エ|オ)$"};

  const japanese_pron_aligner::PronAligner aligner(pron_aligner_data, surface,
                                                   reading);
  auto alignments = aligner.alignment();

  std::vector<bool> keep_as_is;
  RewriteAlignmentWithExceptions(&alignments, &keep_as_is);

  auto maybe_rewrite = [&](int i, int type, absl::string_view prev,
                           std::string* reading) {
    if (options.mode == ToPronConversionOptions::kForTenji &&
        !kTenjiLongVowelTypes.contains(type)) {
      return false;
    }
    bool modified = false;
    if (RE2::PartialMatch(prev, *kLongVowelSuffix[type])) {
      int min_cost = INT_MAX;
      const absl::Span<const absl::string_view> original_vowels(
          options.mode == ToPronConversionOptions::kForTenji && type == 4
              ? *kTenjiOriginalVowelType4
              : (*kOriginalVowel)[type]);
      for (const absl::string_view original_vowel : original_vowels) {
        const std::string q = absl::StrCat(
            original_vowel, alignments[i].second.substr(FirstUtf8CodePointLen(
                                alignments[i].second.data())));
        uint32_t cost = 0;
        if (japanese_pron_aligner::GetAlignmentCost(
                pron_aligner_data, alignments[i].first, q, &cost) &&
            cost < min_cost) {
          *reading = q;
          modified = true;
          min_cost = cost;
        }
      }
    }
    return modified;
  };

  std::string output, prev;
  for (int i = 0; i < alignments.size(); ++i) {
    std::string reading = std::string(alignments[i].second);
    // Keeps the original reading when the surface isn't Kanji or ASCII.
    static LazyRE2 kAllowRe = {"^(\\p{Han}+|[a-zA-Z])$"};
    if (keep_as_is[i]) {
      // Skip to rewrite this token.
    } else if (!RE2::PartialMatch(alignments[i].first, *kAllowRe)) {
      if (reading == "ー" &&
          RE2::PartialMatch(alignments[i].first, *kVowelRe)) {
        reading = japanese_util::ToHiragana(alignments[i].first);
      }
    } else {
      if (i > 0 && absl::StartsWith(reading, "ー")) {
        for (int type = 0; type < 5; ++type)
          if (maybe_rewrite(i, type, prev, &reading)) break;
      }
      reading = ToPron(reading, options);
    }
    absl::StrAppend(&output, reading);
    prev = reading;
  }

  // If surface is in Hiragana, do not make automatic conversion except
  // for the last characters. e.g., 食べよう -> たべよー
  static LazyRE2 kSuffixHiraganaRe = {".+([\\p{Hiragana}ー]{2,2})$"};
  absl::string_view suffix_hiragana1, suffix_hiragana2;
  if (RE2::PartialMatch(surface, *kSuffixHiraganaRe, &suffix_hiragana1) &&
      RE2::PartialMatch(output, *kSuffixHiraganaRe, &suffix_hiragana2) &&
      suffix_hiragana1 == suffix_hiragana2) {
    const auto suffix = ToPron(suffix_hiragana1, options);
    if (suffix_hiragana1 != suffix)
      output = absl::StrCat(
          output.substr(0, output.size() - suffix_hiragana1.size()), suffix);
  }

  return output;
}

std::optional<std::string> MatchPronPrefixIgnoringLongVowels(
    absl::string_view pron_prefix, absl::string_view pron) {
  if (absl::StartsWith(pron, pron_prefix)) return std::string(pron_prefix);
  absl::string_view prefix_remaining = pron_prefix;
  absl::string_view pron_remaining = pron;
  while (!prefix_remaining.empty()) {
    if (pron_remaining.empty()) {
      if (prefix_remaining == "ー")
        return std::string(pron.substr(0, pron_remaining.data() - pron.data()));
      return std::nullopt;
    }
    size_t prefix_cp_len;
    const char32_t prefix_cp = DecodeUtf8(prefix_remaining, &prefix_cp_len);
    size_t pron_cp_len;
    const char32_t pron_cp = DecodeUtf8(pron_remaining, &pron_cp_len);
    if (pron_cp == prefix_cp) {
      prefix_remaining.remove_prefix(prefix_cp_len);
      pron_remaining.remove_prefix(pron_cp_len);
    } else if (prefix_cp == U'ー') {
      prefix_remaining.remove_prefix(prefix_cp_len);
    } else if (pron_cp == U'ー') {
      pron_remaining.remove_prefix(pron_cp_len);
    } else {
      return std::nullopt;
    }
  }
  return std::string(pron.substr(0, pron_remaining.data() - pron.data()));
}

}  // namespace

std::string ToPron(
    const japanese_pron_aligner::PronAlignerData& pron_aligner_data,
    absl::string_view surface, absl::string_view reading,
    const ToPronConversionOptions& options) {
  std::string normalized;
  std::size_t mblen;
  std::vector<absl::string_view> nonhiragana;

  // Remove Non-hiragana part from `reading`.
  {
    absl::string_view input = reading;
    while (!input.empty()) {
      const char32_t c = DecodeUtf8(input, &mblen);
      if (c == 0x30FC || (c >= 0x3041 && c <= 0x309F)) {  // hiragana
        normalized.append(input.data(), mblen);
        nonhiragana.push_back("");
      } else {
        nonhiragana.push_back(absl::string_view(input.data(), mblen));
      }
      input.remove_prefix(mblen);
    }
  }

  const auto output =
      ToPronInternal(pron_aligner_data, surface, normalized, options);

  // Restores escaped non-Hiragana part.
  std::string result;
  absl::string_view pron = output;
  for (const auto& v : nonhiragana) {
    if (v.empty()) {
      const size_t mblen = FirstUtf8CodePointLen(pron);
      result.append(pron.data(), mblen);
      pron.remove_prefix(mblen);
    } else {
      absl::StrAppend(&result, v);
    }
  }
  absl::StrAppend(&result, pron);

  return result;
}

std::string HeuristicallyReplaceHaWithWa(
    const japanese_pron_aligner::PronAlignerData& pron_aligner_data,
    absl::string_view surface, absl::string_view reading) {
  static const std::pair<absl::string_view, absl::string_view>
      kRemovePrefixes[]{
          {"99", "ないんてぃないん"},
          {"007", "ぜろぜろせぶん"},
          {"007", "だぶるおーせぶん"},
      };

  static const LazyRE2 kValidFollowingSurface{R"(^\p{Han})"};

  if (!absl::StrContains(reading, "は")) return std::string(reading);

  // Remove some known prefixes to help alignment.
  std::string result;
  bool removed_known_prefix = false;
  for (const auto [surface_prefix, pron_prefix] : kRemovePrefixes) {
    if (absl::StartsWith(surface, surface_prefix) &&
        absl::StartsWith(reading, pron_prefix)) {
      surface.remove_prefix(surface_prefix.size());
      reading.remove_prefix(pron_prefix.size());
      absl::StrAppend(&result, pron_prefix);
      removed_known_prefix = true;
      break;
    }
  }

  // Remove some non-pronounced characters from the surface to help alignment.
  std::string cleaned_surface =
      absl::StrReplaceAll(surface, {{" ", ""}, {"・", ""}});

  const japanese_pron_aligner::PronAligner aligner(pron_aligner_data,
                                                   cleaned_surface, reading);

  const auto is_excluded = [&](absl::string_view surface_part,
                               absl::string_view reading_part) {
    const absl::string_view surface_before(
        cleaned_surface.data(), surface_part.data() - cleaned_surface.data());

    // よなは is an Okinawan last name, often written in Hiragana.
    // NB: We already know at this point that the surface after this starts
    // with a kanji (see `kValidFollowingSurface`).
    return absl::EndsWith(surface_before, "よな");
  };

  const std::vector<std::pair<absl::string_view, absl::string_view>>&
      alignments = aligner.alignment();
  for (size_t i = 0; i < alignments.size(); ++i) {
    if (!(alignments[i].first == "は" && alignments[i].second == "は") ||
        (i == 0 && !removed_known_prefix) || i == alignments.size() - 1 ||
        !RE2::PartialMatch(alignments[i + 1].first, *kValidFollowingSurface) ||
        is_excluded(alignments[i].first, alignments[i].second)) {
      absl::StrAppend(&result, alignments[i].second);
    } else {
      result.append("わ");
    }
  }
  return result;
}

std::optional<std::string> RomajiReadingToPron(absl::string_view surface,
                                               absl::string_view reading) {
  constexpr absl::string_view kChoonpu = "ー";
  std::string result;
  absl::string_view remaining = reading;
  bool prev_part_choonpu = false;
  for (absl::string_view word :
       absl::StrSplit(surface, absl::ByAnyChar(" -.:·"), absl::SkipEmpty())) {
    if (remaining.empty()) return std::nullopt;
    const std::optional<std::string> word_pron = RomajiToHiraganaPron(word);
    if (!word_pron.has_value()) return std::nullopt;
    const std::string longvowelized_word_pron = ToPron(*word_pron);
    std::string remaining_pron = ToPron(remaining);
    std::optional<std::string> pron_prefix = MatchPronPrefixIgnoringLongVowels(
        longvowelized_word_pron, remaining_pron);
    if (!pron_prefix.has_value() && prev_part_choonpu) {
      // Try to match without the leading ー.
      remaining.remove_prefix(kChoonpu.size());
      remaining_pron = ToPron(remaining);
      pron_prefix = MatchPronPrefixIgnoringLongVowels(longvowelized_word_pron,
                                                      remaining_pron);
      absl::StrAppend(&result, kChoonpu);
    }
    if (!pron_prefix.has_value()) return std::nullopt;
    result.append(*pron_prefix);
    remaining.remove_prefix(pron_prefix->size());
    const absl::string_view remaining_pron_rest =
        absl::string_view(remaining_pron).substr(pron_prefix->size());
    if (remaining_pron_rest == kChoonpu) {
      // Final ー.
      absl::StrAppend(&result, kChoonpu);
      remaining.remove_prefix(kChoonpu.size());
    }
    prev_part_choonpu = absl::StartsWith(remaining_pron_rest, kChoonpu);
  }
  if (!remaining.empty()) return std::nullopt;
  return result;
}

}  // namespace mecari::japanese_pron_converter
