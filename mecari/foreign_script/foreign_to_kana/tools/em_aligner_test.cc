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

#include "mecari/foreign_script/foreign_to_kana/tools/em_aligner.h"

#include <string>
#include <vector>

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari::foreign_to_kana {
namespace {

TEST(EMAlignerTest, SimpleAlignment) {
  EMAligner aligner(/*max_grapheme_span=*/4, /*max_romaji_span=*/4,
                    /*iterations=*/10);

  std::vector<TrainingPair> train_data = {
      {"world", "わーるど"},
      {"word", "わーど"},
  };

  ABSL_ASSERT_OK(aligner.Train(train_data));

  auto alignment_or = aligner.Align("world", "わーるど");
  ABSL_ASSERT_OK(alignment_or.status());
  auto alignment = *alignment_or;

  EXPECT_FALSE(alignment.empty());

  std::string surface;
  std::string reading;
  for (const auto& [g, m] : alignment) {
    surface += g;
    reading += m;
  }
  EXPECT_EQ(surface, "world");
  EXPECT_EQ(reading, "wa-rudo");
}

}  // namespace
}  // namespace mecari::foreign_to_kana
