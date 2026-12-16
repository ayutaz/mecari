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

#include "mecari/pitch_accent/accent_label.h"

#include <cstddef>
#include <optional>
#include <string>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/status_matchers.h"
#include "absl/types/span.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/mallocator/mallocator.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.lite.fbs.h"
#include "subako_nlp/structured_perceptron/mutable_feature_indexer.h"

namespace mecari {

namespace {

absl::Status InitFeatureVectors(
    int num_moras,
    ::subako_nlp::MAllocatorOf<subako_nlp::IndexedFloatFeature>* allocator,
    AccentLabel* accent_label) {
  auto& feature_vectors = *accent_label->mutable_feature_vectors();
  feature_vectors.resize(NumRegularStatesForMoraCount(num_moras));
  for (std::size_t i = 0; i < feature_vectors.size(); ++i) {
    ABSL_ASSIGN_OR_RETURN(
        auto* f, allocator->template New<subako_nlp::IndexedFloatFeature>(1));
    f[0] = {static_cast<subako_nlp::IndexedFloatFeature::IndexType>(i), 1.0f};
    feature_vectors[i] = absl::MakeSpan(f, 1);
  }
  return absl::OkStatus();
}

}  // namespace

TEST(AccentLabelTest, BasicTest) {
  AccentLabel l;

  // Dense candidate index: `(type << 2) | (low_onset << 1) | phrase_start`.
  for (int i = 0; i < 100; ++i) {
    EXPECT_EQ(l.decode_type(i), i / 4);
    EXPECT_EQ(l.decode_begin_group(i), i % 2 == 1);
    EXPECT_EQ(DecodeAccentLowOnset(i), (i / 2) % 2 == 1);
  }

  EXPECT_FALSE(l.has_predicted_accent());
  EXPECT_FALSE(l.has_oracle_accent());
  EXPECT_TRUE(l.predicted_feature_vector().empty());

  l.set_oracle_accent(true, 1);
  EXPECT_TRUE(l.has_oracle_accent());
  EXPECT_EQ(l.oracle_type(), 1);
  EXPECT_TRUE(l.oracle_begin_group());
  EXPECT_FALSE(l.oracle_low_onset());
  EXPECT_EQ(l.GetAccent(),
            (JapaneseAccentLabel{.phrase_start = true, .type = 1}));

  ::subako_nlp::MAllocatorOf<subako_nlp::IndexedFloatFeature> allocator(
      /*chunk_size=*/64);
  ABSL_ASSERT_OK(InitFeatureVectors(/*num_moras=*/2, &allocator, &l));

  EXPECT_EQ(l.feature_vectors_size(), 12);

  subako_nlp::MutableFeatureIndexer fi{
      subako_nlp::FeatureIndexerHashFunction::XXHASH32};
  fi.mutable_weight_vector()->ParseFromString(
      "0.0 1.0 0.3 0.2 2.0 0.1 0.4 0.6 0.5 0.05 0.7 0.8");

  EXPECT_TRUE(l.predicted_feature_vector().empty());

  l.PopulatePredictedAccent(fi);

  EXPECT_EQ(l.score(), 2.0);
  EXPECT_TRUE(l.has_predicted_accent());
  EXPECT_FALSE(l.predicted_begin_group());  // 4 % 2 == 0
  EXPECT_FALSE(l.predicted_low_onset());    // (4 >> 1) % 2 == 0
  EXPECT_EQ(l.predicted_type(), 1);         // 4 >> 2 = 1
  EXPECT_EQ(l.GetAccent(),
            (JapaneseAccentLabel{.phrase_start = false, .type = 1}));

  EXPECT_EQ(l.oracle_feature_vector().data(), l.feature_vector(5).data());
  EXPECT_EQ(l.predicted_feature_vector().data(), l.feature_vector(4).data());

  l.clear_oracle_type();
  EXPECT_EQ(l.oracle_feature_vector().data(), l.feature_vector(4).data());

  l.clear_predicted_type();
  EXPECT_TRUE(l.predicted_feature_vector().empty());
}

TEST(AccentLabelTest, EncodeDecodeLowOnset) {
  EXPECT_EQ(EncodeAccentLabel(true, 2, true), 11);
  EXPECT_TRUE(DecodeAccentLowOnset(11));
  EXPECT_EQ(DecodeAccentDownPitch(11), 2);
  EXPECT_TRUE(DecodeAccentPhraseStart(11));

  // The default register is high onset (Tokyo).
  EXPECT_EQ(EncodeAccentLabel(true, 2), EncodeAccentLabel(true, 2, false));
  EXPECT_EQ(EncodeAccentLabel(true, 2), 9);
  EXPECT_FALSE(DecodeAccentLowOnset(9));

  EXPECT_EQ(DecodeAccentLabel(11),
            (JapaneseAccentLabel{
                .phrase_start = true, .type = 2, .low_onset = true}));
  EXPECT_EQ(DecodeOptionalAccentLabel(0), std::nullopt);
  EXPECT_EQ(DecodeOptionalAccentLabel(12),
            (JapaneseAccentLabel{
                .phrase_start = true, .type = 2, .low_onset = true}));
}

TEST(AccentLabelTest, LowOnsetAccessors) {
  AccentLabel l;
  l.set_oracle_accent(true, 2, /*low_onset=*/true);
  EXPECT_TRUE(l.oracle_low_onset());
  EXPECT_TRUE(l.oracle_begin_group());
  EXPECT_EQ(l.oracle_type(), 2);
  EXPECT_EQ(l.oracle_index(), 12);
  EXPECT_EQ(l.GetOracleAccent(),
            (JapaneseAccentLabel{
                .phrase_start = true, .type = 2, .low_onset = true}));

  l.set_predicted_accent(false, 0, /*low_onset=*/true);
  EXPECT_TRUE(l.predicted_low_onset());
  EXPECT_FALSE(l.predicted_begin_group());
  EXPECT_EQ(l.predicted_type(), 0);
  EXPECT_EQ(l.GetPredictedAccent(),
            (JapaneseAccentLabel{
                .phrase_start = false, .type = 0, .low_onset = true}));
  EXPECT_EQ(l.GetAccent(), l.GetPredictedAccent());

  l.set_predicted_accent(false, 1);
  EXPECT_FALSE(l.predicted_low_onset());

  JapaneseSubNodeAccentLabelData data;
  data.accent_label = &l;
  data.set_oracle_accent(false, 1, /*low_onset=*/true);
  EXPECT_EQ(data.oracle_accent(),
            (JapaneseAccentLabel{
                .phrase_start = false, .type = 1, .low_onset = true}));
}

TEST(AccentLabelTest, NumMorasIsInverseOfNumRegularStates) {
  AccentLabel l;
  EXPECT_EQ(l.num_moras(), 0);
  for (int m = 0; m <= 31; ++m) {
    l.mutable_feature_vectors()->resize(NumRegularStatesForMoraCount(m));
    EXPECT_EQ(l.num_moras(), m);
  }
}

TEST(AccentLabelTest, PrintAccentDebugString) {
  std::string out;
  PrintAccentDebugString(&out, JapaneseAccentLabel{true, 2});
  PrintAccentDebugString(&out, JapaneseAccentLabel{true, 2, true});
  PrintAccentDebugString(&out, JapaneseAccentLabel{false, 0, true});
  EXPECT_EQ(out, "^2^L2>L0");
}

TEST(AccentLabelTest, SizeTest) {
  EXPECT_LE(sizeof(AccentLabel), 40);
  EXPECT_LE(sizeof(SubNodeLinearAccentLabelDebug), 24);
}

TEST(AccentLabelTest, DebugFieldsTest) {
  AccentLabel l;
  EXPECT_FALSE(l.has_debug());
  EXPECT_EQ(l.debug(), nullptr);
  EXPECT_EQ(l.mutable_debug(), nullptr);
  EXPECT_TRUE(l.debug_feature_vectors().empty());

  // Explicit allocation.
  auto* debug = l.allocate_debug();
  ASSERT_NE(debug, nullptr);
  EXPECT_TRUE(l.has_debug());
  EXPECT_EQ(l.debug(), debug);
  EXPECT_EQ(l.mutable_debug(), debug);

  debug->debug_feature_vectors.resize(2);
  debug->debug_feature_vectors[0].push_back({"f0", 1.0f, 0, 0.1f, 0});
  EXPECT_EQ(l.debug_feature_vectors().size(), 2);
  EXPECT_EQ(l.debug_feature_vectors()[0].size(), 1);

  // Test copy preserves debug.
  AccentLabel copy = l;
  EXPECT_TRUE(copy.has_debug());
  EXPECT_NE(copy.debug(), l.debug());
  EXPECT_EQ(copy.debug_feature_vectors().size(), 2);
  EXPECT_EQ(copy.debug_feature_vectors()[0].size(), 1);

  // Test Clear deallocates debug.
  l.Clear();
  EXPECT_FALSE(l.has_debug());
  EXPECT_EQ(l.debug(), nullptr);
}

TEST(AccentLabelTest, AllowedSentinelSpanTest) {
  AccentLabel l;
  auto* fvs = l.mutable_feature_vectors();
  fvs->resize(2);
  (*fvs)[0] = AllowedSentinelSpan();
  (*fvs)[1] = absl::Span<subako_nlp::IndexedFloatFeature>();

  EXPECT_TRUE(l.is_allowed(0));
  EXPECT_FALSE(l.is_allowed(1));
  EXPECT_TRUE(l.feature_vector(0).empty());
  EXPECT_NE(l.feature_vector(0).data(), nullptr);
  EXPECT_TRUE(l.feature_vector(1).empty());
  EXPECT_EQ(l.feature_vector(1).data(), nullptr);
}

}  // namespace mecari
