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

#include "mecari/japanese_text_analysis.h"

#include <algorithm>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "mecari/analyzer_diagnostics.h"
#include "mecari/semiotic/url_matcher.h"
#include "mecari/text.h"

namespace mecari {

namespace {

void PopulateUrlSpans(const Text& text, JapaneseTextAnalysis* analysis,
                      AnalyzerDiagnostics::Section* diagnostics_section) {
  const auto url_spans = FindUrls(text);
  if (!url_spans.empty()) {
    auto& codepoint_url_type = analysis->codepoint_url_type;
    codepoint_url_type.resize(text.size(), UrlSpan::NONE);
    auto begin = codepoint_url_type.begin();
    for (const auto& span : url_spans) {
      std::fill_n(begin + span.begin, span.end - span.begin, span.type);
    }
  }

  if (diagnostics_section != nullptr && !url_spans.empty()) {
    diagnostics_section->AddMessage(absl::StrCat(
        "FindUrlSpans (", url_spans.size(), " results):\n",
        absl::StrJoin(url_spans, "\n",
                      [&text](std::string* out, const UrlSpan& url_span) {
                        absl::StrAppend(out, "[", url_span.begin, ", ",
                                        url_span.end, ") ",
                                        url_span.DebugString(text));
                      })));
  }
}

}  // namespace

absl::Status AnalyzeJapaneseText(const Text& text,
                                 JapaneseTextAnalysis* analysis,
                                 AnalyzerDiagnostics* diagnostics) {
  AnalyzerDiagnostics::Section diagnostics_section;
  analysis->char_categories.Populate(TextSlice{text});
  PopulateUrlSpans(text, analysis,
                   diagnostics != nullptr ? &diagnostics_section : nullptr);
  if (diagnostics != nullptr && !diagnostics_section.messages.empty()) {
    diagnostics_section.title = "AnalyzeJapaneseText";
    diagnostics->sections.push_back(std::move(diagnostics_section));
  }
  return absl::OkStatus();
}

}  // namespace mecari
