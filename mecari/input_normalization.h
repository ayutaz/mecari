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

#ifndef MECARI_INPUT_NORMALIZATION_H_
#define MECARI_INPUT_NORMALIZATION_H_

#include <string>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "unicode/edits.h"

namespace mecari {

struct NormalizeTextOptions {
  // Whether to apply Braille-specific normalization rules:
  // - Circled alphanumerics (e.g. ①) are preserved.
  // - Numbers other than superscripts and subscripts are NFKC-normalized.
  // - Whitespace is preserved (not collapsed, and trailing whitespace is not
  //   removed).
  bool for_braille = false;
};

// Normalizes `text` and applies rewrites according to `options`.
//
// Normalization includes:
// - NFC or NFKC for each code point, depending on the code point and options.
// - Normalizing certain code points according to Mecari-specific mappings.
// - Whitespace collapse and normalization.
// - Leading and trailing whitespace removal (when `for_braille` is false).
//
// If `edits` is non-null, the edits corresponding to the normalization and
// rewrites are recorded in `*edits`.
//
// Note that the `*edits` are overwritten rather than composed with existing
// edits in the `edits` object.
absl::StatusOr<std::string> NormalizeText(const NormalizeTextOptions& options,
                                          absl::string_view text,
                                          icu::Edits* edits = nullptr);

// Normalizes `text` using default options.
inline absl::StatusOr<std::string> NormalizeText(absl::string_view text,
                                                 icu::Edits* edits = nullptr) {
  return NormalizeText(NormalizeTextOptions{}, text, edits);
}

// Applies rewrites to `text` to simplify analysis.
//
// - Replace Choonpu around numbers with half width dash (common typo fix).
// - Replace "=" to "・" around Katakana (disambiguate with math equals sign).
//
// If `edits` is non-null, the changes to `text` are composed onto `*edits`.
// This requires that `*edits` has been initialized (e.g. via
// `edits->addUnchanged(text.size())`).
absl::Status ApplyRewrites(std::string& text, icu::Edits* edits = nullptr);

// Calls `NormalizeText` followed by `ApplyRewrites`.
inline absl::StatusOr<std::string> NormalizeAndRewrite(
    const NormalizeTextOptions& options, absl::string_view text,
    icu::Edits* edits = nullptr) {
  ABSL_ASSIGN_OR_RETURN(std::string out, NormalizeText(options, text, edits));
  ABSL_RETURN_IF_ERROR(ApplyRewrites(out, edits));
  return out;
}

// Calls `NormalizeText`  with default options followed by `ApplyRewrites`.
inline absl::StatusOr<std::string> NormalizeAndRewrite(
    absl::string_view text, icu::Edits* edits = nullptr) {
  ABSL_ASSIGN_OR_RETURN(std::string out,
                        NormalizeText(NormalizeTextOptions{}, text, edits));
  ABSL_RETURN_IF_ERROR(ApplyRewrites(out, edits));
  return out;
}

}  // namespace mecari

#endif  // MECARI_INPUT_NORMALIZATION_H_
