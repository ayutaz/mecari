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

// Extracts invalid romaji bigrams from hiragana_to_romaji.tsv and prints a C++
// header defining `inline constexpr bool kInvalidBigrams[26][26]`.

#include <cstddef>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "absl/container/btree_set.h"
#include "absl/container/flat_hash_set.h"
#include "absl/log/check.h"
#include "absl/strings/ascii.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"

int main(int argc, char** argv) {
  QCHECK_EQ(argc, 2)
      << "Expected a single argument (path to hiragana_to_romaji.tsv).";

  std::ifstream input(argv[1]);
  QCHECK(input.good()) << "Failed to open input: " << argv[1];

  absl::btree_set<std::string> romaji_set;
  std::string line;
  while (std::getline(input, line)) {
    const absl::string_view trimmed = absl::StripAsciiWhitespace(line);
    if (trimmed.empty()) continue;
    const std::vector<absl::string_view> parts = absl::StrSplit(trimmed, '\t');
    if (parts.size() == 2 && parts[1] != "'" && parts[1] != "-") {
      romaji_set.emplace(parts[1]);
    }
  }

  absl::flat_hash_set<std::string> valid_bigrams;
  for (const std::string& r : romaji_set) {
    for (size_t i = 0; i + 1 < r.size(); ++i) {
      valid_bigrams.insert(r.substr(i, 2));
    }
  }
  for (const std::string& r1 : romaji_set) {
    for (const std::string& r2 : romaji_set) {
      valid_bigrams.insert(std::string{r1.back(), r2.front()});
    }
  }
  constexpr absl::string_view kGeminateConsonants = "bcdfghjkmprstvwz";
  for (char c : kGeminateConsonants) {
    valid_bigrams.insert(std::string{c, c});
  }

  std::cout << "#ifndef "
               "MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_INVALID_"
               "ROMAJI_BIGRAMS_H_\n"
            << "#define "
               "MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_INVALID_"
               "ROMAJI_BIGRAMS_H_\n\n"
            << "inline constexpr bool kInvalidBigrams[26][26] = {\n";
  for (int i = 0; i < 26; ++i) {
    std::cout << "  {";
    const char c1 = static_cast<char>('a' + i);
    for (int j = 0; j < 26; ++j) {
      const char c2 = static_cast<char>('a' + j);
      const bool valid = valid_bigrams.contains(std::string{c1, c2});
      std::cout << (valid ? "false" : "true");
      if (j < 25) std::cout << ", ";
    }
    std::cout << "}" << (i < 25 ? ",\n" : "\n");
  }
  std::cout << "};\n\n"
            << "#endif  // "
               "MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_INVALID_"
               "ROMAJI_BIGRAMS_H_\n";
  return 0;
}
