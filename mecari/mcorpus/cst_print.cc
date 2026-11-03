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

#include "mecari/mcorpus/cst_print.h"

#include <ostream>
#include <variant>

#include "absl/strings/string_view.h"
#include "mecari/mcorpus/cst.h"
#include "mecari/mcorpus/defs.h"

namespace mcorpus {

namespace {

void PrintText(std::ostream& out, absl::string_view text) {
  for (const char c : text) {
    if (ShouldEscapeChar(c)) out << '\\';
    out << c;
  }
}

}  // namespace

std::ostream& operator<<(std::ostream& out, const Cst& cst) {
  for (const auto& line : cst.lines) out << line;
  if (cst.lines.empty()) out << "\n";
  return out;
}

std::ostream& operator<<(std::ostream& out, const Cst::Line& line) {
  for (const auto& token : line.tokens) out << token;
  if (line.comment.has_value()) out << line.comment.value();
  out << "\n";
  return out;
}

std::ostream& operator<<(std::ostream& out, const Cst::Token& token) {
  std::visit([&out](const auto& t) { out << t; }, token);
  return out;
}

std::ostream& operator<<(std::ostream& out,
                         const Cst::TokenUnannotated& token) {
  PrintText(out, token.text);
  return out;
}

std::ostream& operator<<(std::ostream& out, const Cst::TokenWithPron& token) {
  if (token.explicit_span) out << kTextBrackets[0];
  PrintText(out, token.text);
  if (token.explicit_span) out << kTextBrackets[1];
  out << kPronBrackets[0];
  PrintText(out, token.pron);
  out << kPronBrackets[1];
  return out;
}

std::ostream& operator<<(std::ostream& out,
                         const Cst::TokenWithPronAndAccent& token) {
  if (token.explicit_span) out << kTextBrackets[0];
  PrintText(out, token.text);
  if (token.explicit_span) out << kTextBrackets[1];
  out << kPronAndAccentBrackets[0];
  PrintText(out, token.pron);
  out << kPronAndAccentBrackets[1];
  return out;
}

std::ostream& operator<<(std::ostream& out, const Cst::Comment& comment) {
  return out << comment.preceding_whitespace << kLineComment << comment.comment;
}

}  // namespace mcorpus
