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

#include "mecari/foreign_script/japanese_transliterator.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/memory/memory.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "mecari/analyzer_diagnostics.h"
#include "mecari/foreign_script/foreign_to_kana/foreign_to_kana.h"
#include "mecari/foreign_script/foreign_to_kana/foreign_to_kana_model_data.lite.fbs.h"
#include "mecari/foreign_script/foreign_to_kana/vocabulary/g2p_vocabulary.h"
#include "mecari/foreign_script/icu_transliterator_to_latin.h"
#include "mecari/foreign_script/romaji_to_hiragana_pron.h"
#include "mecari/japanese_util.h"

namespace mecari {
namespace {
using ::mecari::foreign_to_kana::WordResult;

// Output set for the ICU transliterator is what the en->ja transliterator can
// handle.
constexpr char kSupportedRomajiLatinSet[] = "[a-zA-ZāēīōūĀĒĪŌŪ']";

void AddOutput(std::string&& hiragana,
               std::vector<std::pair<std::string, std::uint8_t>>& out) {
  const unsigned accent = japanese_util::DefaultForeignWordAccentType(hiragana);
  out.emplace_back(
      std::move(hiragana),
      std::min<unsigned>(accent, std::numeric_limits<std::uint8_t>::max()));
}

void AddDiagnosticsMessage(std::string&& message,
                           AnalyzerDiagnostics::Section* diagnostics_section) {
  if (diagnostics_section == nullptr) return;
  diagnostics_section->AddMessage(std::move(message));
}

}  // namespace

absl::StatusOr<std::unique_ptr<JapaneseTransliterator>>
JapaneseTransliterator::Build(
    const mecari::foreign_to_kana::ForeignToKanaModelData& model_data) {
  // Using `new` to access a non-public constructor.
  auto result = absl::WrapUnique(new JapaneseTransliterator());
  ABSL_ASSIGN_OR_RETURN(
      result->foreign_to_kana_converter_,
      mecari::foreign_to_kana::ForeignToKanaConverter::Create(&model_data));

  const mecari::foreign_to_kana::G2PVocabulary& vocabulary =
      result->foreign_to_kana_converter_->vocabulary();
  std::string supported_set = "[a-zA-Z'";
  for (absl::string_view grapheme :
       {"ā", "ą", "à", "â", "ä", "ē", "ê", "ę", "è", "é", "ë", "ě", "ù", "û",
        "ü", "î", "ī", "ū", "ů", "ï", "ö", "ô", "ō", "ý", "ç", "č", "ć", "ř",
        "š", "ť", "ñ", "ň", "ń", "ś", "ł", "ź", "ż", "ž",
        // Same, but uppercase:
        "Ā", "Ą", "À", "Â", "Ä", "Ē", "Ê", "Ę", "È", "É", "Ë", "Ě", "Ù", "Û",
        "Ü", "Î", "Ī", "Ū", "Ů", "Ï", "Ö", "Ô", "Ō", "Ý", "Ç", "Č", "Ć", "Ř",
        "Š", "Ť", "Ñ", "Ň", "Ń", "Ś", "Ł", "Ź", "Ż", "Ž"}) {
    if (const auto entries = vocabulary.Lookup(grapheme);
        entries.begin() != entries.end()) {
      absl::StrAppend(&supported_set, grapheme);
    }
  }
  supported_set += ']';
  ABSL_RETURN_IF_ERROR(result->InitIcuTransliterator(supported_set));
  return result;
}

absl::StatusOr<std::unique_ptr<JapaneseTransliterator>>
JapaneseTransliterator::BuildWithoutData() {
  // Using `new` to access a non-public constructor.
  auto result = absl::WrapUnique(new JapaneseTransliterator());
  ABSL_RETURN_IF_ERROR(result->InitIcuTransliterator(kSupportedRomajiLatinSet));
  return result;
}

absl::Status JapaneseTransliterator::InitIcuTransliterator(
    absl::string_view supported_latin_set) {
  ABSL_ASSIGN_OR_RETURN(icu_transliterator_to_latin_,
                        IcuTransliterator::Build(supported_latin_set));
  return absl::OkStatus();
}

absl::Status JapaneseTransliterator::TransliterateToLatin(
    absl::string_view input, std::vector<std::string>* out) const {
  return icu_transliterator_to_latin_->Transliterate(input, out);
}

absl::StatusOr<std::vector<std::pair<std::string, std::uint8_t>>>
JapaneseTransliterator::Transliterate(absl::string_view surface,
                                      AnalyzerDiagnostics* diagnostics) const {
  // TODO: Use "Russian-Japanese" rule to translate Cyrillic
  // TODO: Support language hints
  AnalyzerDiagnostics::Section* diagnostics_section = nullptr;
  if (diagnostics != nullptr) {
    diagnostics->sections.emplace_back();
    diagnostics_section = &diagnostics->sections.back();
    diagnostics_section->title = absl::StrCat("Transliterate [", surface, "]");
  }

  std::vector<std::pair<std::string, std::uint8_t>> pron_parts;
  for (const absl::string_view input :
       absl::StrSplit(surface, ' ', absl::SkipEmpty())) {
    ABSL_RETURN_IF_ERROR(
        TransliterateOne(input, pron_parts, diagnostics_section));
  }
  if (pron_parts.empty()) {
    return absl::InvalidArgumentError(
        absl::StrCat("Failed to transliterate [", surface, "]"));
  }
  return pron_parts;
}

absl::StatusOr<std::vector<mecari::foreign_to_kana::WordResult>>
JapaneseTransliterator::MaybeConvert(absl::string_view input) const {
  if (!foreign_to_kana_converter_.has_value()) {
    return absl::InternalError(
        "ForeignToKanaConverterData is missing from this model.");
  }
  return foreign_to_kana_converter_->Convert(input);
}

absl::Status JapaneseTransliterator::TransliterateOne(
    absl::string_view input,
    std::vector<std::pair<std::string, std::uint8_t>>& out,
    AnalyzerDiagnostics::Section* diagnostics_section) const {
  auto append_diagnostics = [&diagnostics_section](std::string message) {
    AddDiagnosticsMessage(std::move(message), diagnostics_section);
  };

  if (std::optional<std::string> as_romaji = RomajiToHiraganaPron(input);
      as_romaji.has_value()) {
    AddOutput(*std::move(as_romaji), out);
    append_diagnostics(
        absl::StrCat("Transliterated to Hiragana treating input as Romaji: [",
                     input, "] → [", out.back().first, "]"));
    return absl::OkStatus();
  }

  if (!foreign_to_kana_converter_.has_value()) {
    // Model was built without data (BuildWithoutData). We only support
    // Romaji transliteration. Try ICU transliterator to Latin, and then
    // RomajiToHiraganaPron.
    std::vector<std::string> icu_output;
    const absl::Status status = TransliterateToLatin(input, &icu_output);
    if (!status.ok()) {
      append_diagnostics(absl::StrCat("Failed to transliterate [", input,
                                      "] to Latin: ", status.message()));
      return status;
    }
    if (icu_output.empty()) {
      append_diagnostics(absl::StrCat(
          "Empty output from IcuTransliteratorToLatin for [", input, "]"));
      return absl::InternalError(absl::StrCat(
          "Empty output from IcuTransliteratorToLatin for ", input));
    }
    for (const std::string& transliterated : icu_output) {
      if (transliterated.empty()) continue;
      if (std::optional<std::string> as_romaji =
              RomajiToHiraganaPron(transliterated);
          as_romaji.has_value()) {
        AddOutput(*std::move(as_romaji), out);
        append_diagnostics(absl::StrCat(
            "Transliterated to Hiragana treating ICU output as Romaji: [",
            transliterated, "] → [", out.back().first, "]"));
      } else {
        append_diagnostics(absl::StrCat(
            "Failed to transliterate to Hiragana: [", transliterated, "]"));
        return absl::InvalidArgumentError(absl::StrCat(
            "Failed to transliterate to Hiragana: [", transliterated, "]"));
      }
    }
    if (out.empty()) {
      return absl::InvalidArgumentError(
          absl::StrCat("Failed to transliterate [", input, "]"));
    }
    return absl::OkStatus();
  }

  ABSL_ASSIGN_OR_RETURN(std::vector<WordResult> results, MaybeConvert(input));
  for (WordResult& result : results) {
    if (result.hiragana.ok()) {
      AddOutput(*std::move(result.hiragana), out);
      append_diagnostics(
          absl::StrCat("Transliterated to Hiragana via ForeignToKana: [",
                       result.surface, "] → [", out.back().first, "]"));
    } else {
      // No coverage in the ForeignToKanaConverter, try again with the output
      // of the ICU transliterator.
      std::vector<std::string> icu_output;
      const absl::Status status =
          TransliterateToLatin(result.surface, &icu_output);
      if (!status.ok()) {
        append_diagnostics(absl::StrCat("Failed to transliterate [",
                                        result.surface,
                                        "] to Latin: ", status.message()));
        return status;
      }
      if (icu_output.empty()) {
        append_diagnostics(
            absl::StrCat("Empty output from IcuTransliteratorToLatin for [",
                         result.surface, "]"));
        return absl::InternalError(absl::StrCat(
            "Empty output from IcuTransliteratorToLatin for ", result.surface));
      }
      for (const std::string& transliterated : icu_output) {
        if (transliterated.empty()) continue;
        if (std::optional<std::string> as_romaji =
                RomajiToHiraganaPron(transliterated);
            as_romaji.has_value()) {
          AddOutput(*std::move(as_romaji), out);
          append_diagnostics(absl::StrCat(
              "Transliterated to Hiragana treating ICU output as Romaji: [",
              transliterated, "] → [", out.back().first, "]"));
        } else if (absl::StatusOr<std::vector<WordResult>> second_results =
                       MaybeConvert(transliterated);
                   second_results.ok()) {
          for (WordResult& second_result : *second_results) {
            if (second_result.hiragana.ok()) {
              AddOutput(*std::move(second_result.hiragana), out);
              append_diagnostics(absl::StrCat(
                  "Transliterated ICU output to Hiragana via ForeignToKana: "
                  "[",
                  transliterated, "] → [", out.back().first, "]"));
            } else {
              append_diagnostics(absl::StrCat(
                  "Failed to transliterate ICU output to Hiragana: [",
                  transliterated, "] ",
                  second_result.hiragana.status().message()));
              return absl::InternalError(absl::StrCat(
                  "Failed to transliterate ICU output to Hiragana: [",
                  transliterated, "] ",
                  second_result.hiragana.status().message()));
            }
          }
        } else {
          append_diagnostics(absl::StrCat(
              "Failed to transliterate to Hiragana: [", transliterated, "]"));
          return absl::InternalError(absl::StrCat(
              "Failed to transliterate ICU output to Hiragana: [",
              transliterated, "] ", second_results.status().message()));
        }
      }
    }
  }
  if (out.empty()) {
    return absl::InvalidArgumentError(
        absl::StrCat("Failed to transliterate [", input, "]"));
  }
  return absl::OkStatus();
}

}  // namespace mecari
