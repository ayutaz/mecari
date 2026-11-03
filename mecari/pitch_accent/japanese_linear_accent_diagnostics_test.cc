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

#include "mecari/pitch_accent/japanese_linear_accent_diagnostics.h"

#include <string>

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/structured_perceptron/feature.h"

namespace mecari {
namespace {

using ::subako_nlp::DebugFeatureVector;
using ::subako_nlp::IndexedFloatFeature;
using ::testing::HasSubstr;

TEST(JapaneseLinearAccentDiagnosticsTest,
     AccentFeaturesAndScoresDiagnosticsFormatsAndSorts) {
  DebugFeatureVector dfvec = {
      {"low_score", 1.0f, 10, 0.5f, 0},
      {"invalid_feature", 1.0f, IndexedFloatFeature::kInvalidIndex, 99.0f, 0},
      {"high_score", 1.0f, 20, 3.2f, 0},
      {"med_score", 1.0f, 30, 1.5f, 0},
  };

  const std::string formatted = AccentFeaturesAndScoresDiagnostics(dfvec);

  // Invalid feature must be filtered out.
  EXPECT_THAT(formatted, ::testing::Not(HasSubstr("invalid_feature")));

  // Must be sorted in descending order of score: 3.20 -> 1.50 -> 0.50.
  const auto high_pos = formatted.find("high_score");
  const auto med_pos = formatted.find("med_score");
  const auto low_pos = formatted.find("low_score");

  ASSERT_NE(high_pos, std::string::npos);
  ASSERT_NE(med_pos, std::string::npos);
  ASSERT_NE(low_pos, std::string::npos);

  EXPECT_LT(high_pos, med_pos);
  EXPECT_LT(med_pos, low_pos);

  EXPECT_THAT(formatted, HasSubstr("3.20\thigh_score\t1\t20"));
}

TEST(JapaneseLinearAccentDiagnosticsTest,
     AccentFeaturesAndScoresDiagnosticsHandlesEmpty) {
  EXPECT_TRUE(AccentFeaturesAndScoresDiagnostics({}).empty());

  DebugFeatureVector only_invalid = {
      {"invalid", 1.0f, IndexedFloatFeature::kInvalidIndex, 1.0f, 0},
  };
  EXPECT_TRUE(AccentFeaturesAndScoresDiagnostics(only_invalid).empty());
}

}  // namespace
}  // namespace mecari
