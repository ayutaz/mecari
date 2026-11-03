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

// Builds a memory-mappable Marisa trie dictionary from text key files.

#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <ios>
#include <string>
#include <vector>

#include "absl/flags/flag.h"
#include "absl/flags/parse.h"
#include "absl/log/check.h"
#include "marisa/base.h"
#include "marisa/keyset.h"
#include "marisa/trie.h"

ABSL_FLAG(std::string, output, "", "Output file path.");
ABSL_FLAG(int, num_tries, MARISA_DEFAULT_NUM_TRIES, "Number of tries.");
ABSL_FLAG(int, cache_level, 3, "Cache level [1, 5].");
ABSL_FLAG(bool, binary_tail, false, "Use binary tail mode.");

int main(int argc, char** argv) {
  std::vector<char*> positional = absl::ParseCommandLine(argc, argv);
  const std::string output = absl::GetFlag(FLAGS_output);
  QCHECK(!output.empty()) << "--output is required.";
  QCHECK_GT(positional.size(), 1u) << "At least one input file is required.";

  marisa::Keyset keyset;
  for (std::size_t i = 1; i < positional.size(); ++i) {
    std::ifstream in(positional[i], std::ios::binary);
    QCHECK(in.good()) << "Failed to open input: " << positional[i];
    std::string line;
    while (std::getline(in, line)) {
      const std::string::size_type delim_pos = line.find_last_of('\t');
      float weight = 1.0f;
      if (delim_pos != std::string::npos) {
        char* end_of_value = nullptr;
        weight = static_cast<float>(
            std::strtod(&line[delim_pos + 1], &end_of_value));
        if (*end_of_value == '\0') {
          line.resize(delim_pos);
        }
      }
      keyset.push_back(line.c_str(), line.length(), weight);
    }
  }

  marisa::CacheLevel cache_level = MARISA_NORMAL_CACHE;
  switch (absl::GetFlag(FLAGS_cache_level)) {
    case 1:
      cache_level = MARISA_TINY_CACHE;
      break;
    case 2:
      cache_level = MARISA_SMALL_CACHE;
      break;
    case 3:
      cache_level = MARISA_NORMAL_CACHE;
      break;
    case 4:
      cache_level = MARISA_LARGE_CACHE;
      break;
    case 5:
      cache_level = MARISA_HUGE_CACHE;
      break;
    default:
      QCHECK(false) << "Invalid cache_level";
  }

  const marisa::TailMode tail_mode =
      absl::GetFlag(FLAGS_binary_tail) ? MARISA_BINARY_TAIL : MARISA_TEXT_TAIL;

  marisa::Trie trie;
  trie.build(keyset, absl::GetFlag(FLAGS_num_tries) | tail_mode |
                         MARISA_DEFAULT_ORDER | cache_level);
  trie.save(output.c_str());
  return 0;
}
