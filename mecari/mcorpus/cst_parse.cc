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

#include "mecari/mcorpus/cst_parse.h"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/escaping.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "mecari/mcorpus/cst.h"
#include "mecari/mcorpus/defs.h"
#include "subako_nlp/unicode/utf8_decode.h"

namespace mcorpus {

namespace {

using ::subako_nlp::IsStructurallyValidUtf8;
using ::subako_nlp::Utf8StrLen;

std::string AsStr(char c) { return absl::CHexEscape(std::string(1, c)); }

}  // namespace

std::optional<ParseError> ParseLineToCstOrError(absl::string_view input,
                                                Cst::Line* result) {
  if (!IsStructurallyValidUtf8(input))
    return ParseError{ParseError::kNoLineNum, 0, 0, "Invalid UTF-8"};

  std::size_t cur_pos = 0;
  const auto make_error = [&cur_pos, input](std::string message) {
    // Input should be to be valid UTF-8 at this point.
    //
    // Parse errors can only occur at special symbols which are all ASCII or at
    // the end of the input so `input.substr(cur_pos)` is also valid UTF-8.
    absl::StatusOr<size_t> code_point_pos =
        Utf8StrLen(input.substr(0, cur_pos));
    if (!code_point_pos.ok()) {
      LOG(ERROR) << "Failed to get code point count for [0, " << cur_pos
                 << "): " << code_point_pos.status() << "\n  input: ["
                 << absl::Utf8SafeCHexEscape(input)
                 << "]\n  error: " << message;
      code_point_pos = 0;
    }
    return ParseError{ParseError::kNoLineNum, *code_point_pos, cur_pos,
                      std::move(message)};
  };

  enum {
    IN_TEXT = 0,
    AFTER_EXPLICIT_TEXT_END = 1,
    IN_BACKSLASH_ESCAPE,
    IN_PRON,
    IN_PRON_WITH_ACCENT,
    AFTER_PRON_END
  } state = IN_TEXT,
    prev_state = IN_TEXT;
  bool in_explicit_text = false;  // text span indicated explicitly by []
  std::string buf;
  for (const char c : input) {
    ++cur_pos;
    if (state != IN_BACKSLASH_ESCAPE) {
      if (c == '\\') {
        // A backslash escape after a closing bracket starts the text state.
        if (state == AFTER_EXPLICIT_TEXT_END || state == AFTER_PRON_END) {
          state = IN_TEXT;
          in_explicit_text = false;
        }
        prev_state = state;
        state = IN_BACKSLASH_ESCAPE;
        continue;
      } else if (c == '#') {
        const std::size_t preceding_whitespace_end =
            buf.find_last_not_of(" \t") + 1;
        std::string preceding_whitespace = buf.substr(preceding_whitespace_end);
        buf.erase(preceding_whitespace_end);
        result->comment = Cst::Comment{std::move(preceding_whitespace),
                                       std::string(input.substr(cur_pos))};
        break;
      }
    }
    switch (state) {
      case IN_TEXT: {
        if (c == kTextBrackets[0]) {
          in_explicit_text = true;
          if (!buf.empty()) {
            result->tokens.push_back(Cst::Token{Cst::TokenUnannotated{buf}});
            buf.clear();
          }
        } else if (in_explicit_text && c == kTextBrackets[1]) {
          state = AFTER_EXPLICIT_TEXT_END;
        } else if (!in_explicit_text && c == kPronBrackets[0]) {
          if (buf.empty())
            return make_error(absl::StrCat("unexpected [", AsStr(c),
                                           "] (not preceded by text)"));
          result->tokens.push_back(
              Cst::Token{Cst::TokenWithPron{buf, "", /*explicit_span=*/false}});
          buf.clear();
          state = IN_PRON;
        } else if (!in_explicit_text && c == kPronAndAccentBrackets[0]) {
          if (buf.empty())
            return make_error(absl::StrCat("unexpected [", AsStr(c),
                                           "] (not preceded by text)"));
          result->tokens.push_back(Cst::Token{
              Cst::TokenWithPronAndAccent{buf, "", /*explicit_span=*/false}});
          buf.clear();
          state = IN_PRON_WITH_ACCENT;
        } else if (ShouldEscapeChar(c)) {
          return make_error(absl::StrCat("unexpected [", AsStr(c),
                                         "] (must be escaped in input text)"));
        } else {
          buf += c;
        }
      } break;
      case AFTER_EXPLICIT_TEXT_END: {
        if (c == kPronBrackets[0]) {
          result->tokens.push_back(
              Cst::Token{Cst::TokenWithPron{buf, "", /*explicit_span=*/true}});
          state = IN_PRON;
        } else if (c == kPronAndAccentBrackets[0]) {
          result->tokens.push_back(Cst::Token{
              Cst::TokenWithPronAndAccent{buf, "", /*explicit_span=*/true}});
          state = IN_PRON_WITH_ACCENT;
        } else {
          // Back up to avoid slicing the input at a non-trailing code unit.
          --cur_pos;
          return make_error(absl::StrCat(
              "Explicit text span [...] must be followed by ",
              AsStr(kPronBrackets[0]), " or ", AsStr(kPronAndAccentBrackets[0]),
              ", got [", AsStr(c), "]"));
        }
        buf.clear();
      } break;
      case IN_PRON: {
        if (c == kPronBrackets[1]) {
          auto& token = std::get<Cst::TokenWithPron>(result->tokens.back());
          token.pron = buf;
          buf.clear();
          if (token.pron.empty() && token.text.empty())
            return make_error("Both text and pron and pron are empty");
          state = AFTER_PRON_END;
        } else if (ShouldEscapeChar(c)) {
          return make_error(
              absl::StrCat("unexpected [", AsStr(c),
                           "] (must be escaped in pronunciations)"));
        } else {
          buf += c;
        }
      } break;
      case IN_PRON_WITH_ACCENT: {
        if (c == kPronAndAccentBrackets[1]) {
          auto& token =
              std::get<Cst::TokenWithPronAndAccent>(result->tokens.back());
          token.pron = buf;
          buf.clear();
          if (token.pron.empty() && token.text.empty())
            return make_error("Both text and pron and pron are empty");
          state = AFTER_PRON_END;
        } else if (ShouldEscapeChar(c)) {
          return make_error(
              absl::StrCat("unexpected [", AsStr(c),
                           "] (must be escaped in pronunciations)"));
        } else {
          buf += c;
        }
      } break;
      case AFTER_PRON_END: {
        if (c == kTextBrackets[0]) {
          in_explicit_text = true;
          state = IN_TEXT;
        } else if (ShouldEscapeChar(c)) {
          return make_error(
              absl::StrCat("unexpected [", AsStr(c),
                           "] (must be escaped in pronunciations)"));
        } else {
          buf += c;
          in_explicit_text = false;
          state = IN_TEXT;
        }
      } break;
      case IN_BACKSLASH_ESCAPE: {
        buf += c;
        state = prev_state;
      } break;
    }
  }

  switch (state) {
    case IN_TEXT:
      if (in_explicit_text)
        return make_error(absl::StrCat("unclosed ", AsStr(kTextBrackets[0])));
      if (!buf.empty())
        result->tokens.push_back(
            Cst::Token{Cst::TokenUnannotated{std::move(buf)}});
      break;
    case IN_PRON:
      return make_error(absl::StrCat("unclosed ", AsStr(kPronBrackets[0])));
    case IN_PRON_WITH_ACCENT:
      return make_error(
          absl::StrCat("unclosed ", AsStr(kPronAndAccentBrackets[0])));
    case IN_BACKSLASH_ESCAPE:
      return make_error("trailing \\");
    case AFTER_EXPLICIT_TEXT_END:
      return make_error(
          absl::StrCat("Explicit text span [...] must be followed by ",
                       AsStr(kPronBrackets[0]), " or ",
                       AsStr(kPronAndAccentBrackets[0]), ", got end-of-input"));
    case AFTER_PRON_END:
      break;
  }

  return std::nullopt;
}

ParseError::operator std::string() const {
  if (line_num == ParseError::kNoLineNum)
    return absl::StrCat("Parse error at code point ", line_code_point_pos,
                        " (byte ", line_byte_pos, "): ", message);
  return absl::StrCat("Parse error on line ", line_num, " at code point ",
                      line_code_point_pos, " (byte ", line_byte_pos,
                      "): ", message);
}

ParseError::operator absl::Status() const {
  return absl::InvalidArgumentError(std::string(*this));
}

std::vector<ParseError> ParseCorpusToCstOrErrors(absl::string_view input,
                                                 Cst* result) {
  std::vector<ParseError> errors;
  std::size_t line_num = 0;
  for (absl::string_view line : absl::StrSplit(input, '\n')) {
    // Skip the empty string after the last \n or when the input is empty.
    if (line.data() == input.data() + input.size()) break;
    ++line_num;
    Cst::Line cst_line;
    auto error = ParseLineToCstOrError(line, &cst_line);
    if (error.has_value()) {
      error->line_num = line_num;
      errors.push_back(std::move(error).value());
      continue;
    }
    result->lines.push_back(cst_line);
  }
  return errors;
}

absl::Status ParseCorpusToCst(absl::string_view input, Cst* result) {
  const auto errors = ParseCorpusToCstOrErrors(input, result);
  if (!errors.empty()) {
    return absl::InvalidArgumentError(absl::StrJoin(
        errors, "\n", [](std::string* out, const ParseError& error) {
          out->append(std::string(error));
        }));
  }
  return absl::OkStatus();
}

absl::StatusOr<Cst> ParseCorpusToCst(absl::string_view input) {
  Cst cst;
  ABSL_RETURN_IF_ERROR(ParseCorpusToCst(input, &cst));
  return cst;
}

absl::Status ParseLineToCst(absl::string_view input, Cst::Line* result) {
  auto error = ParseLineToCstOrError(input, result);
  if (error.has_value()) return absl::Status(std::move(error).value());
  return absl::OkStatus();
}

absl::StatusOr<Cst::Line> ParseLineToCst(absl::string_view input) {
  Cst::Line result;
  ABSL_RETURN_IF_ERROR(ParseLineToCst(input, &result));
  return result;
}

}  // namespace mcorpus
