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

#include "mecari/foreign_script/foreign_to_kana/tools/train_and_eval.h"

#include <string>
#include <utility>
#include <vector>

#include "absl/status/status_matchers.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari::foreign_to_kana::tools {
namespace {

using ::testing::UnorderedElementsAre;

constexpr char kInactiveAlignment[] =
    "i|i|1.0 n|n.|1.0 a|a|1.0 c|ku|1.0 t|th|1.0 i|i|1.0 ve|bu|1.0";

TEST(TrainAndEvalTest, BuildVocabulary) {
  ABSL_ASSERT_OK_AND_ASSIGN(
      AlignmentWithEmissions alignment,
      ParseAlignmentWithProbabilities(kInactiveAlignment));
  std::vector<AlignmentWithEmissions> alignments = {std::move(alignment)};
  auto vocab = BuildVocabulary(alignments, 0.0);
  EXPECT_EQ(vocab.size(), 6);
  EXPECT_THAT(vocab["i"],
              UnorderedElementsAre(std::pair<std::string, float>("i", 1.0f)));
  EXPECT_THAT(vocab["n"],
              UnorderedElementsAre(std::pair<std::string, float>("n.", 1.0f)));
  EXPECT_THAT(vocab["a"],
              UnorderedElementsAre(std::pair<std::string, float>("a", 1.0f)));
  EXPECT_THAT(vocab["c"],
              UnorderedElementsAre(std::pair<std::string, float>("ku", 1.0f)));
  EXPECT_THAT(vocab["t"],
              UnorderedElementsAre(std::pair<std::string, float>("th", 1.0f)));
  EXPECT_THAT(vocab["ve"],
              UnorderedElementsAre(std::pair<std::string, float>("bu", 1.0f)));
}

TEST(TrainAndEvalTest, RunTrainingAndEval) {
  flatbuffers::FlatBufferBuilder fbb;

  ABSL_ASSERT_OK_AND_ASSIGN(
      AlignmentWithEmissions alignment,
      ParseAlignmentWithProbabilities(kInactiveAlignment));
  std::vector<AlignmentWithEmissions> alignments = {std::move(alignment)};
  auto vocab = BuildVocabulary(alignments, 0.0);

  std::vector<Example> train_pairs = {
      {"inactive", "in.akuthibu"},
  };
  std::vector<Example> test_pairs = {
      {"active", "akuthibu"},
  };

  ABSL_ASSERT_OK_AND_ASSIGN(
      const TrainingResult result,
      RunTrainingAndEval(fbb, vocab, train_pairs, test_pairs,
                         {.arow = 3.6f, .fobos = 0.04f}));
  EXPECT_FALSE(result.metrics.empty());
  EXPECT_GT(result.model.o, 0);
}

}  // namespace
}  // namespace mecari::foreign_to_kana::tools
