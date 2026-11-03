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

#include <string>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/filesystem.h"
#include "mecari/foreign_script/foreign_to_kana/tools/em_aligner.h"
#include "mecari/testing/get_runfiles_dir.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari::foreign_to_kana {
namespace {

TEST(AlignTest, RunTests) {
  ABSL_ASSERT_OK_AND_ASSIGN(
      const std::string contents,
      mecari::filesystem::GetContents(
          ::mecari::testing::GetDataDependencyFilepath(
              "mecari/mecari/foreign_script/foreign_to_kana/tools/"
              "testdata/align_training_data.test")));
  const std::vector<absl::string_view> sections =
      absl::StrSplit(contents, "\n--\n");
  ASSERT_EQ(sections.size(), 2);

  std::vector<TrainingPair> pairs;
  for (absl::string_view line :
       absl::StrSplit(sections[0], '\n', absl::SkipEmpty())) {
    if (absl::StartsWith(line, "#")) continue;
    std::vector<absl::string_view> parts = absl::StrSplit(line, '\t');
    if (parts.size() == 2) {
      pairs.push_back({std::string(parts[0]), std::string(parts[1])});
    }
  }

  EMAligner aligner(/*max_grapheme_span=*/4, /*max_romaji_span=*/4,
                    /*iterations=*/10);
  ABSL_ASSERT_OK(aligner.Train(pairs));

  std::string output;
  for (const auto& pair : pairs) {
    ABSL_ASSERT_OK_AND_ASSIGN(EMAligner::Alignment alignment,
                              aligner.Align(pair.surface, pair.hiragana));
    std::string aligned_str;
    for (const auto& [g, r] : alignment) {
      absl::StrAppend(&aligned_str, "[", g, "|", r, "]");
    }
    absl::StrAppend(&output, pair.surface, "\t", pair.hiragana, "\t",
                    aligned_str, "\n");
  }

  EXPECT_EQ(output, sections[1]);
}

}  // namespace
}  // namespace mecari::foreign_to_kana
