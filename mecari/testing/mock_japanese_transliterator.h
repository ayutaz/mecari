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

#ifndef MECARI_TESTING_MOCK_JAPANESE_TRANSLITERATOR_H_
#define MECARI_TESTING_MOCK_JAPANESE_TRANSLITERATOR_H_

#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/analyzer_diagnostics.h"
#include "mecari/foreign_script/japanese_transliterator.h"
#include "mecari/japanese_util.h"

namespace mecari {

class MockTransliterator : public JapaneseTransliterator {
 public:
  MockTransliterator(
      std::initializer_list<std::pair<absl::string_view,
                                      std::initializer_list<absl::string_view>>>
          results = {})
      : results_(results) {}

  absl::StatusOr<std::vector<std::pair<std::string, std::uint8_t>>>
  Transliterate(absl::string_view surface,
                AnalyzerDiagnostics* diagnostics) const override {
    const auto it = results_.find(surface);
    QCHECK(it != results_.end()) << " for surface [" << surface << "]";
    std::vector<std::pair<std::string, std::uint8_t>> result;
    for (const absl::string_view pron : it->second) {
      result.emplace_back(pron,
                          japanese_util::DefaultForeignWordAccentType(pron));
    }
    if (result.empty()) {
      // Error is expected.
      return absl::InternalError("Unsupported transliteration input");
    }
    return result;
  }

 private:
  absl::flat_hash_map<absl::string_view, std::vector<absl::string_view>>
      results_;
};

}  // namespace mecari

#endif  // MECARI_TESTING_MOCK_JAPANESE_TRANSLITERATOR_H_
