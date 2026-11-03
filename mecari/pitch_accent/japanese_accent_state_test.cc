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

#include "mecari/pitch_accent/japanese_accent_state.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

TEST(JapaneseAccentStateTest, ConstructionAndAccessors) {
  static_assert(sizeof(JapaneseAccentState) == 1);

  const JapaneseAccentState default_null;
  EXPECT_TRUE(default_null.is_null());
  EXPECT_FALSE(default_null.is_after_down_pitch());
  EXPECT_FALSE(default_null.is_regular());
  EXPECT_EQ(default_null, JapaneseAccentState::Null());

  const JapaneseAccentState cont_0_before(/*phrase_start=*/false, /*type=*/0,
                                          /*is_after_down_pitch=*/false);
  EXPECT_EQ(cont_0_before.id(), 0);
  EXPECT_TRUE(cont_0_before.is_regular());
  EXPECT_FALSE(cont_0_before.phrase_start());
  EXPECT_EQ(cont_0_before.type(), 0);
  EXPECT_FALSE(cont_0_before.is_after_down_pitch());
  EXPECT_FALSE(cont_0_before.has_down_pitch_in_phrase());

  const JapaneseAccentState cont_0_after(/*phrase_start=*/false, /*type=*/0,
                                         /*is_after_down_pitch=*/true);
  EXPECT_EQ(cont_0_after, JapaneseAccentState::AfterDownPitch());
  EXPECT_FALSE(cont_0_after.is_regular());
  EXPECT_FALSE(cont_0_after.phrase_start());
  EXPECT_EQ(cont_0_after.type(), 0);
  EXPECT_TRUE(cont_0_after.is_after_down_pitch());
  EXPECT_TRUE(cont_0_after.has_down_pitch_in_phrase());

  const JapaneseAccentState start_0(/*phrase_start=*/true, /*type=*/0,
                                    /*is_after_down_pitch=*/false);
  EXPECT_EQ(start_0.id(), 1);
  EXPECT_EQ(start_0, JapaneseAccentState(/*phrase_start=*/true, /*type=*/0,
                                         /*is_after_down_pitch=*/true));
  EXPECT_TRUE(start_0.phrase_start());
  EXPECT_EQ(start_0.type(), 0);
  EXPECT_FALSE(start_0.has_down_pitch_in_phrase());

  const JapaneseAccentState cont_1(/*phrase_start=*/false, /*type=*/1);
  EXPECT_EQ(cont_1.id(), 2);
  EXPECT_FALSE(cont_1.phrase_start());
  EXPECT_EQ(cont_1.type(), 1);
  EXPECT_TRUE(cont_1.has_down_pitch_in_phrase());

  const JapaneseAccentState start_1(JapaneseAccentLabel{true, 1});
  EXPECT_EQ(start_1.id(), 3);
  EXPECT_TRUE(start_1.phrase_start());
  EXPECT_EQ(start_1.type(), 1);
  EXPECT_TRUE(start_1.has_down_pitch_in_phrase());

  EXPECT_EQ(JapaneseAccentState(/*phrase_start=*/false, /*type=*/2).id(), 4);
  EXPECT_EQ(JapaneseAccentState(/*phrase_start=*/true, /*type=*/2).id(), 5);
}

TEST(JapaneseAccentStateTest, CanTransitionTo) {
  const JapaneseAccentState start_0(true, 0, false);
  const JapaneseAccentState start_1(true, 1, false);
  const JapaneseAccentState cont_0_before(false, 0, false);
  const JapaneseAccentState cont_0_after(false, 0, true);
  const JapaneseAccentState cont_1(false, 1, false);

  // Starting a new phrase is always valid from any state.
  for (JapaneseAccentState prev :
       {start_0, start_1, cont_0_before, cont_0_after, cont_1}) {
    EXPECT_TRUE(prev.CanTransitionTo(start_0));
    EXPECT_TRUE(prev.CanTransitionTo(start_1));
  }

  // Before down-pitch (^0 or >0 before down-pitch): can continue with >0
  // (before) or >1, but not >0 (after).
  for (JapaneseAccentState prev : {start_0, cont_0_before}) {
    EXPECT_TRUE(prev.CanTransitionTo(cont_0_before));
    EXPECT_TRUE(prev.CanTransitionTo(cont_1));
    EXPECT_FALSE(prev.CanTransitionTo(cont_0_after));
  }

  // After down-pitch (^1, >1, or >0 after down-pitch): can only continue the
  // phrase with >0 (after), not >0 (before) or >1.
  for (JapaneseAccentState prev : {start_1, cont_1, cont_0_after}) {
    EXPECT_TRUE(prev.CanTransitionTo(cont_0_after));
    EXPECT_FALSE(prev.CanTransitionTo(cont_0_before));
    EXPECT_FALSE(prev.CanTransitionTo(cont_1));
  }
}

TEST(JapaneseAccentStateTest, FormatDescription) {
  EXPECT_EQ(JapaneseAccentState::Null().FormatDescription(), "null");
  EXPECT_EQ(JapaneseAccentState::AfterDownPitch().FormatDescription(), "after");

  EXPECT_EQ(JapaneseAccentState(false, 0).FormatDescription(), "0");
  EXPECT_EQ(JapaneseAccentState(false, 1).FormatDescription(), "1");
  EXPECT_EQ(JapaneseAccentState(false, 2).FormatDescription(), "2");

  EXPECT_EQ(JapaneseAccentState(true, 0).FormatDescription(), "^0");
  EXPECT_EQ(JapaneseAccentState(true, 1).FormatDescription(), "^1");
  EXPECT_EQ(JapaneseAccentState(true, 2).FormatDescription(), "^2");
}

}  // namespace
}  // namespace mecari
