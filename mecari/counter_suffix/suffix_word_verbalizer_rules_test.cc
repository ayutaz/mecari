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

#include "mecari/counter_suffix/suffix_word_verbalizer_rules.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/counter_suffix/suffix_word_verbalizer_rules_matchers.lite.fbs.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari::counter_suffix {
namespace {

using ::absl_testing::IsOkAndHolds;

TEST(GetGeneralCounterCategoryTest, Default6) {
  EXPECT_THAT(GetGeneralCounterCategory("パーセント", "ぱーせんと"),
              IsOkAndHolds(GeneralCategory::DEFAULT_6));
  EXPECT_THAT(GetGeneralCounterCategory("%", "ぱーせんと"),
              IsOkAndHolds(GeneralCategory::DEFAULT_6));
}

TEST(GetGeneralCounterCategoryTest, Default7) {
  EXPECT_THAT(GetGeneralCounterCategory("ヶ月", "かげつ"),
              IsOkAndHolds(GeneralCategory::DEFAULT_7));
  EXPECT_THAT(GetGeneralCounterCategory("ヶ国", "かこく"),
              IsOkAndHolds(GeneralCategory::DEFAULT_7));
  EXPECT_THAT(GetGeneralCounterCategory("カ国", "かこく"),
              IsOkAndHolds(GeneralCategory::DEFAULT_7));
  EXPECT_THAT(GetGeneralCounterCategory("ケ国", "かこく"),
              IsOkAndHolds(GeneralCategory::DEFAULT_7));
  EXPECT_THAT(GetGeneralCounterCategory("ヵ年", "かねん"),
              IsOkAndHolds(GeneralCategory::DEFAULT_7));
}

TEST(GetGeneralCounterCategoryTest, Default8) {
  EXPECT_THAT(GetGeneralCounterCategory("チーム", "ちーむ"),
              IsOkAndHolds(GeneralCategory::DEFAULT_8));

  EXPECT_THAT(GetGeneralCounterCategory("棟", "とー"),
              IsOkAndHolds(GeneralCategory::DEFAULT_8));
}

TEST(GetGeneralCounterCategoryTest, Nano) {
  EXPECT_THAT(GetGeneralCounterCategory("ナノ", "なの"),
              IsOkAndHolds(GeneralCategory::NONE));
  EXPECT_THAT(GetGeneralCounterCategory("nK", "なのけるびん"),
              IsOkAndHolds(GeneralCategory::NONE));
}

TEST(GetGeneralCounterCategoryTest, KaiFloor) {
  EXPECT_THAT(GetGeneralCounterCategory("階", "かい"),
              IsOkAndHolds(GeneralCategory::KAI_FLOOR));
  EXPECT_THAT(GetGeneralCounterCategory("F", "かい"),
              IsOkAndHolds(GeneralCategory::KAI_FLOOR));
}

}  // namespace
}  // namespace mecari::counter_suffix
