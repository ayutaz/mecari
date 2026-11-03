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

#include "mecari/japanese_pron_and_lex_accent.h"

#include <ostream>

#include "absl/strings/escaping.h"

namespace mecari {

std::ostream& operator<<(std::ostream& out,
                         const PronAndLexAccent& pron_and_accent) {
  out << absl::Utf8SafeCHexEscape(pron_and_accent.pron);
  if (pron_and_accent.has_accent())
    out << "_" << static_cast<int>(pron_and_accent.accent);
  return out;
}

std::ostream& operator<<(std::ostream& out,
                         const PronAndLexAccents& pron_and_accents) {
  out << absl::Utf8SafeCHexEscape(pron_and_accents.pron);
  auto it = pron_and_accents.accents.begin();
  const auto end = pron_and_accents.accents.end();
  if (it != end) out << '_' << static_cast<int>(*it++);
  while (it != end) out << ',' << static_cast<int>(*it++);
  return out;
}

}  // namespace mecari
