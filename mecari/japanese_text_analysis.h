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

#ifndef MECARI_JAPANESE_TEXT_ANALYSIS_H_
#define MECARI_JAPANESE_TEXT_ANALYSIS_H_

#include <vector>

#include "absl/status/status.h"
#include "mecari/analyzer_diagnostics.h"
#include "mecari/char_category/japanese_char_categories.h"
#include "mecari/semiotic/url_matcher.h"
#include "mecari/text.h"

namespace mecari {

// Analysis of Japanese text.
// Used for lattice population and feature extraction.
struct JapaneseTextAnalysis {
  // A URL type of each code point.
  // This vector is empty when the input contains no URLs.
  std::vector<UrlSpan::Type> codepoint_url_type;

  JapaneseCharacterCategories char_categories;

  void Clear() {
    codepoint_url_type.clear();
    char_categories.Clear();
  }
};

absl::Status AnalyzeJapaneseText(const Text& text,
                                 JapaneseTextAnalysis* analysis,
                                 AnalyzerDiagnostics* diagnostics);

}  // namespace mecari

#endif  // MECARI_JAPANESE_TEXT_ANALYSIS_H_
