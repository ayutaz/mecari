// Copyright 2026 Google LLC.
// Modified 2026 by The Mecari Keihan fork contributors.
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

  // Low-onset (Keihan 低起式) states carry an "L" marker.
  EXPECT_EQ(JapaneseAccentState(true, 2, false, true).FormatDescription(),
            "^L2");
  EXPECT_EQ(JapaneseAccentState(false, 0, false, true).FormatDescription(),
            "L0");
}

TEST(JapaneseAccentStateTest, TokyoIdsUnchanged) {
  EXPECT_EQ(JapaneseAccentState(false, 0, false).id(), 0);
  EXPECT_EQ(JapaneseAccentState(true, 3, false).id(), 7);
  EXPECT_EQ(JapaneseAccentState::AfterDownPitch().id(), 64);
  EXPECT_EQ(JapaneseAccentState::Null().id(), 255);
}

// Feature-key IDs of all high-onset (Tokyo) states keep the original
// `(type << 1) | phrase_start` encoding, and the explicit-ID constructor still
// accepts them.
TEST(JapaneseAccentStateTest, TokyoIdsUnchangedForAllTypes) {
  for (int type = 0; type <= 31; ++type) {
    for (bool ps : {false, true}) {
      const JapaneseAccentState s(ps, type, false);
      EXPECT_EQ(s.id(), (type << 1) | ps) << "type=" << type << " ps=" << ps;
      EXPECT_FALSE(s.low_onset());
      EXPECT_EQ(JapaneseAccentState(s.id()), s);
    }
  }
}

TEST(JapaneseAccentStateTest, LowOnsetIds) {
  const JapaneseAccentState s(true, 2, false, /*low_onset=*/true);
  EXPECT_TRUE(s.low_onset());
  EXPECT_EQ(s.id(), 0x80 | (2 << 1) | 1);               // 133
  EXPECT_EQ(s.dense_index(), (2 << 2) | (1 << 1) | 1);  // 11
}

TEST(JapaneseAccentStateTest, LowOnsetRoundTrip) {
  for (int type = 0; type <= 31; ++type) {
    for (bool ps : {false, true}) {
      for (bool low : {false, true}) {
        const JapaneseAccentState s(ps, type, false, low);
        EXPECT_TRUE(s.is_regular());
        EXPECT_EQ(s.phrase_start(), ps);
        EXPECT_EQ(s.type(), type);
        EXPECT_EQ(s.low_onset(), low);
        EXPECT_EQ(s.id(), (low ? 0x80 : 0) | (type << 1) | ps);
        EXPECT_EQ(s.dense_index(), EncodeAccentLabel(ps, type, low));
        EXPECT_EQ(JapaneseAccentState(s.id()), s);
      }
    }
  }
}

TEST(JapaneseAccentStateTest, SpecialStatesHaveNoRegister) {
  // After the nucleus the register no longer matters: a low-onset
  // continuation after the down-pitch is the single `AfterDownPitch()` state.
  EXPECT_EQ(JapaneseAccentState(false, 0, /*is_after_down_pitch=*/true,
                                /*low_onset=*/true),
            JapaneseAccentState::AfterDownPitch());
  EXPECT_FALSE(JapaneseAccentState::AfterDownPitch().low_onset());
  EXPECT_FALSE(JapaneseAccentState::Null().low_onset());
  EXPECT_EQ(JapaneseAccentState(JapaneseAccentLabel{true, 2, true}),
            JapaneseAccentState(true, 2, false, true));
}

TEST(JapaneseAccentStateTest, RegisterMustMatchBeforeNucleus) {
  // A low-onset phrase head without a nucleus (^L0): the continuation of the
  // same phrase must keep the register until the nucleus.
  const JapaneseAccentState low_head(true, 0, false, true);
  EXPECT_FALSE(
      low_head.CanTransitionTo(JapaneseAccentState(false, 2, false, false)));
  EXPECT_TRUE(
      low_head.CanTransitionTo(JapaneseAccentState(false, 2, false, true)));
  EXPECT_TRUE(
      low_head.CanTransitionTo(JapaneseAccentState(false, 0, false, true)));
  EXPECT_FALSE(
      low_head.CanTransitionTo(JapaneseAccentState(false, 0, false, false)));

  const JapaneseAccentState high_head(true, 0, false, false);
  EXPECT_TRUE(
      high_head.CanTransitionTo(JapaneseAccentState(false, 2, false, false)));
  EXPECT_FALSE(
      high_head.CanTransitionTo(JapaneseAccentState(false, 2, false, true)));

  // A low-onset head that already has its nucleus (^L2): like in Tokyo, only
  // `AfterDownPitch()` may continue the phrase, whatever the register.
  const JapaneseAccentState low_head_with_nucleus(true, 2, false, true);
  EXPECT_FALSE(low_head_with_nucleus.CanTransitionTo(
      JapaneseAccentState(false, 2, false, false)));
  EXPECT_FALSE(low_head_with_nucleus.CanTransitionTo(
      JapaneseAccentState(false, 2, false, true)));
  EXPECT_TRUE(low_head_with_nucleus.CanTransitionTo(
      JapaneseAccentState::AfterDownPitch()));

  // A new phrase of either register may always start.
  for (JapaneseAccentState prev : {low_head, high_head, low_head_with_nucleus,
                                   JapaneseAccentState::AfterDownPitch()}) {
    EXPECT_TRUE(
        prev.CanTransitionTo(JapaneseAccentState(true, 0, false, true)));
    EXPECT_TRUE(
        prev.CanTransitionTo(JapaneseAccentState(true, 3, false, false)));
  }
}

TEST(JapaneseAccentStateTest, StateCount) {
  EXPECT_EQ(NumRegularStatesForMoraCount(3), 16);
  EXPECT_EQ(JapaneseAccentState::NumRegularStatesForMoraCount(3), 16);
}

TEST(JapaneseAccentStateTest, FromDenseIndexIsInverseOfDenseIndex) {
  static_assert(
      JapaneseAccentState::FromDenseIndex(EncodeAccentLabel(true, 2, true))
          .id() == (0x80 | (2 << 1) | 1));
  static_assert(JapaneseAccentState::AfterDownPitch().dense_index() == 128);
  static_assert(JapaneseAccentState::Null().dense_index() == 255);
  for (size_t i = 0; i < JapaneseAccentState::NumRegularStatesForMoraCount(
                             JapaneseAccentState::kMaxRepresentableMoraCount);
       ++i) {
    const JapaneseAccentState s = JapaneseAccentState::FromDenseIndex(i);
    EXPECT_TRUE(s.is_regular()) << i;
    EXPECT_EQ(static_cast<size_t>(s.dense_index()), i);
    EXPECT_EQ(s, JapaneseAccentState(DecodeAccentLabel(i))) << i;
  }
}

}  // namespace
}  // namespace mecari
