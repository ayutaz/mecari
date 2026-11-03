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

#include "mecari/semiotic/japanese_ratio_verbalization.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/testing/readings_matcher.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::IsOkAndHolds;
using ::mecari::testing::ReadingsAre;

TEST(VerbalizeRatioTest, Basic) {
  EXPECT_THAT(VerbalizeRatio("16", "9", PronType::kProns),
              IsOkAndHolds(ReadingsAre({"じゅー", "ろく", "たい", "きゅー"})));
  EXPECT_THAT(VerbalizeRatio("16", "9", PronType::kReadings),
              IsOkAndHolds(ReadingsAre({"じゅう", "ろく", "たい", "きゅう"})));
}

TEST(VerbalizeRatioTest, Sandhi) {
  EXPECT_THAT(VerbalizeRatio("0", "0", PronType::kProns),
              IsOkAndHolds(ReadingsAre({"れー", "たい", "れー"})));
  EXPECT_THAT(VerbalizeRatio("1", "1", PronType::kProns),
              IsOkAndHolds(ReadingsAre({"いっ", "たい", "いち"})));
  EXPECT_THAT(VerbalizeRatio("11", "1", PronType::kProns),
              IsOkAndHolds(ReadingsAre({"じゅー", "いっ", "たい", "いち"})));
  EXPECT_THAT(VerbalizeRatio("8", "8", PronType::kProns),
              IsOkAndHolds(ReadingsAre({"はち", "たい", "はち"})));
  EXPECT_THAT(VerbalizeRatio("10", "10", PronType::kProns),
              IsOkAndHolds(ReadingsAre({"じゅっ", "たい", "じゅー"})));
}

}  // namespace
}  // namespace mecari
