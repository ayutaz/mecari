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

#include "mecari/foreign_script/icu_transliterator_to_latin.h"

#include <cstdint>
#include <memory>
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
#include "unicode/parseerr.h"
#include "unicode/stringpiece.h"
#include "unicode/translit.h"
#include "unicode/uniset.h"
#include "unicode/unistr.h"
#include "unicode/utf8.h"
#include "unicode/utrans.h"
#include "unicode/utypes.h"

namespace mecari {
namespace {

absl::StatusOr<std::unique_ptr<icu::UnicodeSet>> BuildUnicodeSet(
    absl::string_view supported_latin_set) {
  UErrorCode error_code = U_ZERO_ERROR;
  auto result = std::make_unique<icu::UnicodeSet>(
      icu::UnicodeString::fromUTF8(icu::StringPiece(
          supported_latin_set.data(),
          static_cast<std::int32_t>(supported_latin_set.size()))),
      error_code);
  if (U_FAILURE(error_code)) {
    return absl::InternalError(
        absl::StrCat("Failed to initialize icu::UnicodeSet from ",
                     supported_latin_set, ": ", u_errorName(error_code)));
  }
  result->add(U' ');  // Always allow spaces.
  result->freeze();
  return result;
}

std::string IcuToLatinTransliteratorId(absl::string_view supported_latin_set) {
  // See https://unicode-org.github.io/icu/userguide/transforms/general
  return absl::StrCat("Latin; [^", supported_latin_set, "] Latin-ASCII; Lower");
}

absl::StatusOr<std::unique_ptr<icu::Transliterator>> BuildIcuTransliterator(
    absl::string_view id) {
  UErrorCode error_code = U_ZERO_ERROR;
  UParseError parse_error;
  auto* result = icu::Transliterator::createInstance(
      icu::UnicodeString::fromUTF8(
          icu::StringPiece(id.data(), static_cast<std::int32_t>(id.size()))),
      UTRANS_FORWARD, parse_error, error_code);
  if (error_code == U_INVALID_ID) {
    return absl::InvalidArgumentError(
        absl::StrCat("Failed to initialize icu::Transliterator, id \"", id,
                     "\" not found."));
  }
  if (U_FAILURE(error_code)) {
    return absl::InternalError(absl::StrCat(
        "Failed to initialize icu::Transliterator at offset ",
        parse_error.offset, " for id \"", id, "\": ", u_errorName(error_code)));
  }
  return std::unique_ptr<icu::Transliterator>(result);
}

absl::StatusOr<std::string> RemoveNotInSet(const icu::UnicodeSet& unicode_set,
                                           absl::string_view utf8_text) {
  std::string result;
  result.reserve(utf8_text.size());
  const auto length = static_cast<std::int32_t>(utf8_text.size());
  for (std::int32_t offset = 0; offset < length;) {
    UChar32 c;
    const std::int32_t prev_offset = offset;
    U8_NEXT(utf8_text, offset, length, c);
    if (c < 0) {
      return absl::InternalError(absl::StrCat("Invalid UTF8 at byte ", offset));
    }
    if (unicode_set.contains(c)) {
      absl::StrAppend(&result,
                      utf8_text.substr(prev_offset, offset - prev_offset));
    }
  }
  return result;
}

}  // namespace

// static
absl::StatusOr<std::unique_ptr<IcuTransliteratorToLatin>>
IcuTransliteratorToLatin::Build(absl::string_view supported_latin_set) {
  ABSL_ASSIGN_OR_RETURN(
      auto output_set,
      BuildUnicodeSet(supported_latin_set.empty() ? "[a-z]"
                                                  : supported_latin_set));
  ABSL_ASSIGN_OR_RETURN(
      auto icu_transliterator,
      BuildIcuTransliterator(IcuToLatinTransliteratorId(supported_latin_set)));
  return absl::WrapUnique(new IcuTransliteratorToLatin(
      std::move(output_set), std::move(icu_transliterator)));
}

IcuTransliteratorToLatin::IcuTransliteratorToLatin(
    std::unique_ptr<const icu::UnicodeSet> output_set,
    std::unique_ptr<const icu::Transliterator> transliterator)
    : output_set_(std::move(output_set)),
      transliterator_(std::move(transliterator)) {}

absl::Status IcuTransliteratorToLatin::Transliterate(
    absl::string_view input, std::vector<std::string>* out) const {
  const icu::UnicodeString unistr = icu::UnicodeString::fromUTF8(
      icu::StringPiece(input.data(), static_cast<std::int32_t>(input.size())));

  absl::string_view result;
  std::string result_buf;
  if (output_set_->containsAll(unistr)) {
    result = input;
  } else {
    icu::UnicodeString transliterated_unistr = unistr;
    transliterator_->transliterate(transliterated_unistr);

    // Max UTF-8 size is 3x UTF-16 size.
    result_buf.reserve(transliterated_unistr.length() * 3);
    transliterated_unistr.toUTF8String(result_buf);
    result = result_buf;
  }

  // The transliteration output may contain spaces. For example, for input
  // in Han with no spaces between the logograms, a space is inserted
  // between each logogram.
  for (const absl::string_view word :
       absl::StrSplit(result, ' ', absl::SkipEmpty())) {
    ABSL_ASSIGN_OR_RETURN(std::string clean,
                          RemoveNotInSet(*output_set_, word));
    if (clean.empty()) continue;
    out->push_back(std::move(clean));
  }
  return absl::OkStatus();
}

}  // namespace mecari
