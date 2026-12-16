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

#include "mecari/pitch_accent/japanese_accent_feature_extractor.h"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <set>
#include <string>
#include <vector>

#include "absl/log/check.h"
#include "absl/status/status_matchers.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/strings/strip.h"
#include "absl/types/span.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_moras.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/keihan_lexical_accent.h"
#include "mecari/pitch_accent/accent_label.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor_config.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor_config.pb.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor_data_manip.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "mecari/pitch_accent/japanese_accent_state.h"
#include "mecari/pitch_accent/japanese_allowed_accent_labels.h"
#include "mecari/subnodes_iterator.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/structured_perceptron/feature_indexer.lite.fbs.h"
#include "subako_nlp/structured_perceptron/mutable_feature_indexer.h"

namespace mecari {
namespace {

using Node = JapaneseNodeMecari;

using ::testing::Contains;
using ::testing::ElementsAre;
using ::testing::HasSubstr;
using ::testing::IsSupersetOf;
using ::testing::Not;
using ::testing::StartsWith;

TEST(GetLeftSurfacesTest, BasicTest) {
  Node node0("A");
  Node node1("B");
  Node node2("C");
  std::vector<Node*> nodes = {&node0, &node1, &node2};
  EXPECT_THAT(GetLeftSurfaces<2>(nodes, 0), ElementsAre("", ""));
  EXPECT_THAT(GetLeftSurfaces<2>(nodes, 1), ElementsAre("A", ""));
  EXPECT_THAT(GetLeftSurfaces<2>(nodes, 2), ElementsAre("B", "A"));
}

TEST(GetRightSurfacesTest, BasicTest) {
  Node node0("A");
  Node node1("B");
  Node node2("C");
  std::vector<Node*> nodes = {&node0, &node1, &node2};
  EXPECT_THAT(GetRightSurfaces<2>(nodes, 0), ElementsAre("B", "C"));
  EXPECT_THAT(GetRightSurfaces<2>(nodes, 1), ElementsAre("C", ""));
  EXPECT_THAT(GetRightSurfaces<2>(nodes, 2), ElementsAre("", ""));
}

TEST(GetLeftPronsTest, BasicTest) {
  Node node0;
  node0.set_prons({{"a"}, {"b"}});
  Node node1;
  node1.set_prons({{"c"}, {"d"}, {"e"}});
  Node node2;
  node2.set_prons({{"f"}});
  std::vector<Node*> nodes = {&node0, &node1, &node2};
  EXPECT_THAT(GetLeftProns<2>(nodes, 0, 0), ElementsAre("sil", "sil"));
  EXPECT_THAT(GetLeftProns<2>(nodes, 1, 0), ElementsAre("b", "a"));
  EXPECT_THAT(GetLeftProns<2>(nodes, 1, 1), ElementsAre("c", "b"));
  EXPECT_THAT(GetLeftProns<2>(nodes, 2, 0), ElementsAre("e", "d"));
  EXPECT_THAT(GetLeftProns<4>(nodes, 2, 0), ElementsAre("e", "d", "c", "b"));
}

TEST(GetRightPronsTest, BasicTest) {
  Node node0;
  node0.set_prons({{"a"}, {"b"}});
  Node node1;
  node1.set_prons({{"c"}, {"d"}, {"e"}});
  Node node2;
  node2.set_prons({{"f"}});
  std::vector<Node*> nodes = {&node0, &node1, &node2};
  EXPECT_THAT(GetRightProns<2>(nodes, 0, 0), ElementsAre("b", "c"));
  EXPECT_THAT(GetRightProns<2>(nodes, 0, 1), ElementsAre("c", "d"));
  EXPECT_THAT(GetRightProns<2>(nodes, 1, 0), ElementsAre("d", "e"));
  EXPECT_THAT(GetRightProns<2>(nodes, 1, 2), ElementsAre("f", "sil"));
}

TEST(JapaneseAccentFeatureExtractorTest, ExtractEdgeFeatures) {
  using FE = JapaneseAccentFeatureExtractor;
  Node node0("あ");
  node0.set_prons({{"あ"}});
  node0.subnodes[0].set_pron("あ");
  const uint8_t lex0[] = {1};
  node0.subnodes[0].set_lex_accent_type(absl::MakeConstSpan(lex0));

  Node node1("い");
  node1.set_prons({{"い"}});
  node1.subnodes[0].set_pron("い");
  const uint8_t lex1[] = {0};
  node1.subnodes[0].set_lex_accent_type(absl::MakeConstSpan(lex1));

  std::vector<Node*> nodes = {&node0, &node1};
  auto subnodes = MakeSubNodesRange(absl::MakeConstSpan(nodes));
  auto it_from = subnodes.begin();
  auto it_to = subnodes.begin();
  ++it_to;

  FE::EdgeFeatures ef;
  FE::ExtractEdgeFeatures(it_from, JapaneseAccentState(1), it_to,
                          JapaneseAccentState(0), ef);
  EXPECT_THAT(ef, ElementsAre("1:0", "1/1:1/0", "1/1/1:1/0/0"));
}

class ScoreEdgeCacheTest : public ::testing::TestWithParam<AccentSystem> {};

INSTANTIATE_TEST_SUITE_P(AccentSystems, ScoreEdgeCacheTest,
                         ::testing::Values(AccentSystem::kTokyo,
                                           AccentSystem::kKeihan));

// The edge weight cache is indexed by `dense_index()`, so low-onset states
// must score the same through the cache (Keihan) or the fallback (Tokyo, whose
// cache has no low-onset entries) as through uncached feature lookups.
TEST_P(ScoreEdgeCacheTest,
       ScoreEdgeMatchesUncachedAcrossCachedAndUncachedRegimes) {
  using FE = JapaneseAccentFeatureExtractor;

  // Keihan-type lexical accents too: Keihan-type models score them uncached,
  // Tokyo-type models ignore them.
  auto make_node = [](absl::string_view pron,
                      absl::Span<const uint8_t> lex_accents) {
    Node node(pron);
    node.set_prons({{pron}});
    node.subnodes[0].set_pron(pron);
    node.subnodes[0].set_lex_accent_type(lex_accents);
    KeihanLexicalAccents keihan;
    keihan.Add({.low_onset = false, .type = 0});
    keihan.Add({.low_onset = true, .type = lex_accents.back()});
    node.subnodes[0].set_keihan_lex_accents(keihan);
    return node;
  };

  // Cover mora counts within and beyond kMaxCachedLexMoras (5) and
  // kMaxCachedMoras (7).
  const uint8_t lex_1[] = {0, 1};
  const uint8_t lex_5[] = {0, 5};
  const uint8_t lex_6[] = {1, 6};
  const uint8_t lex_8[] = {0, 8};
  Node node_1m = make_node("あ", lex_1);
  Node node_5m = make_node("あいうえお", lex_5);
  Node node_6m = make_node("あいうえおか", lex_6);
  Node node_8m = make_node("あいうえおかきく", lex_8);

  const std::vector<const Node::value_type*> subnodes = {
      &node_1m.subnodes[0],
      &node_5m.subnodes[0],
      &node_6m.subnodes[0],
      &node_8m.subnodes[0],
  };
  const std::vector<JapaneseAccentState> states = {
      JapaneseAccentState(/*phrase_start=*/false, /*type=*/0),
      JapaneseAccentState(/*phrase_start=*/true, /*type=*/1),
      JapaneseAccentState(/*phrase_start=*/false, /*type=*/0,
                          /*is_after_down_pitch=*/false, /*low_onset=*/true),
      JapaneseAccentState(/*phrase_start=*/true, /*type=*/0,
                          /*is_after_down_pitch=*/false, /*low_onset=*/true),
      JapaneseAccentState(/*phrase_start=*/false, /*type=*/1,
                          /*is_after_down_pitch=*/false, /*low_onset=*/true),
      JapaneseAccentState::AfterDownPitch(),
      JapaneseAccentState::Null(),
  };

  subako_nlp::MutableFeatureIndexer mutable_fi(
      subako_nlp::FeatureIndexerHashFunction::XXHASH32);
  FE::EdgeFeatures ef;
  for (const auto* from_sub : subnodes) {
    for (JapaneseAccentState from_state : states) {
      for (const auto* to_sub : subnodes) {
        for (JapaneseAccentState to_state : states) {
          FE::ExtractEdgeFeatures(*from_sub, from_state, *to_sub, to_state, ef,
                                  GetParam());
          for (const std::string& feature : ef) {
            const auto id = mutable_fi.id(feature);
            (*mutable_fi.mutable_weight_vector())[id] =
                1.0f + 0.125f * static_cast<float>(id);
          }
        }
      }
    }
  }

  flatbuffers::FlatBufferBuilder fbb;
  const auto config_offset = CreateJapaneseAccentFeatureExtractorConfig(
      fbb, FE::kLatestVersion, static_cast<uint32_t>(GetParam()));
  ABSL_ASSERT_OK_AND_ASSIGN(const auto fi_offset, mutable_fi.Save(&fbb));
  fbb.Finish(
      CreateJapaneseAccentFeatureExtractorData(fbb, config_offset, fi_offset));
  const auto* data = flatbuffers::GetRoot<JapaneseAccentFeatureExtractorData>(
      fbb.GetBufferPointer());

  // `uncached_fe` has no `EdgeWeightCache` (uses `ScoreFeature` fallback).
  // `cached_fe` initializes `EdgeWeightCache` from `data`.
  FE uncached_fe(&mutable_fi, data->config(),
                 /*suffix_word_verbalizer=*/nullptr);
  FE cached_fe(data, /*suffix_word_verbalizer=*/nullptr);

  for (const auto* from_sub : subnodes) {
    const size_t from_moras = LengthInMora(from_sub->pron());
    for (JapaneseAccentState from_state : states) {
      for (const auto* to_sub : subnodes) {
        const size_t to_moras = LengthInMora(to_sub->pron());
        for (JapaneseAccentState to_state : states) {
          FE::ExtractEdgeFeatures(*from_sub, from_state, *to_sub, to_state, ef,
                                  GetParam());
          float expected_score = 0.0f;
          for (const std::string& feature : ef) {
            expected_score += mutable_fi.GetWeight(mutable_fi.id(feature));
          }
          EXPECT_GT(expected_score, 0.0f);

          const float uncached_score = uncached_fe.ScoreEdge(
              *from_sub, from_moras, from_state, *to_sub, to_moras, to_state);
          const float cached_score = cached_fe.ScoreEdge(
              *from_sub, from_moras, from_state, *to_sub, to_moras, to_state);
          EXPECT_FLOAT_EQ(uncached_score, expected_score);
          EXPECT_FLOAT_EQ(cached_score, expected_score);
        }
      }
    }
  }
}

flatbuffers::FlatBufferBuilder MakeConfig(AccentSystem accent_system) {
  flatbuffers::FlatBufferBuilder fbb;
  fbb.Finish(CreateJapaneseAccentFeatureExtractorConfig(
      fbb, JapaneseAccentFeatureExtractor::kLatestVersion,
      static_cast<uint32_t>(accent_system)));
  return fbb;
}

const JapaneseAccentFeatureExtractorConfig* GetConfig(
    const flatbuffers::FlatBufferBuilder& fbb) {
  return flatbuffers::GetRoot<JapaneseAccentFeatureExtractorConfig>(
      fbb.GetBufferPointer());
}

TEST(JapaneseAccentFeatureExtractorTest, AccentSystemComesFromConfig) {
  using FE = JapaneseAccentFeatureExtractor;
  // No config, and a config written without `accent_system` (old models):
  // Tokyo.
  EXPECT_EQ(FE(/*feature_indexer=*/nullptr, /*config=*/nullptr,
               /*suffix_word_verbalizer=*/nullptr)
                .accent_system(),
            AccentSystem::kTokyo);
  flatbuffers::FlatBufferBuilder old_fbb;
  old_fbb.Finish(
      CreateJapaneseAccentFeatureExtractorConfig(old_fbb, FE::kLatestVersion));
  EXPECT_EQ(FE(nullptr, GetConfig(old_fbb), nullptr).accent_system(),
            AccentSystem::kTokyo);

  const auto keihan_fbb = MakeConfig(AccentSystem::kKeihan);
  EXPECT_EQ(FE(nullptr, GetConfig(keihan_fbb), nullptr).accent_system(),
            AccentSystem::kKeihan);
}

TEST(JapaneseAccentFeatureExtractorDataManipTest, CarriesAccentSystem) {
  fbsproto::JapaneseAccentFeatureExtractorConfig proto;
  proto.set_version(JapaneseAccentFeatureExtractor::kLatestVersion);
  proto.set_accent_system(static_cast<uint32_t>(AccentSystem::kKeihan));

  flatbuffers::FlatBufferBuilder fbb;
  fbb.Finish(FromProto(&fbb, proto));
  const auto* config = GetConfig(fbb);
  EXPECT_EQ(config->version(), JapaneseAccentFeatureExtractor::kLatestVersion);
  EXPECT_EQ(config->accent_system(), 1);

  flatbuffers::FlatBufferBuilder copy_fbb;
  copy_fbb.Finish(Copy(&copy_fbb, config));
  EXPECT_EQ(GetConfig(copy_fbb)->accent_system(), 1);
}

// A Tokyo-type config must serialize to the same bytes as before the
// `accent_system` field existed (a table with only `version`).
TEST(JapaneseAccentFeatureExtractorDataManipTest, TokyoConfigBytesUnchanged) {
  fbsproto::JapaneseAccentFeatureExtractorConfig proto;
  proto.set_version(JapaneseAccentFeatureExtractor::kLatestVersion);
  flatbuffers::FlatBufferBuilder fbb;
  fbb.Finish(FromProto(&fbb, proto));

  flatbuffers::FlatBufferBuilder old_fbb;
  const auto start = old_fbb.StartTable();
  old_fbb.AddElement<uint32_t>(/*field=*/4,
                               JapaneseAccentFeatureExtractor::kLatestVersion,
                               /*def=*/0);
  old_fbb.Finish(flatbuffers::Offset<JapaneseAccentFeatureExtractorConfig>(
      old_fbb.EndTable(start)));

  EXPECT_EQ(
      absl::string_view(reinterpret_cast<const char*>(fbb.GetBufferPointer()),
                        fbb.GetSize()),
      absl::string_view(
          reinterpret_cast<const char*>(old_fbb.GetBufferPointer()),
          old_fbb.GetSize()));
  EXPECT_EQ(GetConfig(fbb)->accent_system(), 0);
}

// Runs `InitFeatureVectors` for a single subnode with pronunciation `pron` and
// returns whether each dense candidate index is allowed.
std::vector<bool> AllowedCandidates(absl::string_view pron,
                                    AccentSystem accent_system,
                                    JapaneseAccentPhraseBeginRule begin_rule =
                                        JapaneseAccentPhraseBeginRule::kAny) {
  JapaneseLatticeMecari lattice;
  CHECK_OK(lattice.SetText(pron));
  Node node(pron);
  node.set_prons({{pron}});
  auto& subnode = node.subnodes[0];
  subnode.set_pron(pron);
  const std::vector<absl::string_view> moras = SplitIntoMoras(pron);
  CHECK_OK(JapaneseAccentFeatureExtractor::InitFeatureVectors(
      moras, begin_rule, &lattice, &subnode, accent_system));
  std::vector<bool> allowed;
  for (std::size_t i = 0; i < subnode.accent_label->feature_vectors_size();
       ++i) {
    allowed.push_back(subnode.accent_label->is_allowed(i));
  }
  return allowed;
}

TEST(InitFeatureVectorsTest, TokyoDisallowsLowOnset) {
  const std::vector<bool> allowed =
      AllowedCandidates("あめ", AccentSystem::kTokyo);
  ASSERT_EQ(static_cast<int>(allowed.size()), NumRegularStatesForMoraCount(2));
  for (std::size_t i = 0; i < allowed.size(); ++i) {
    EXPECT_EQ(allowed[i], !DecodeAccentLowOnset(i)) << "index " << i;
  }
}

TEST(InitFeatureVectorsTest, KeihanAllowsLowOnsetExceptPhraseInitialL1) {
  const std::vector<bool> allowed =
      AllowedCandidates("あめ", AccentSystem::kKeihan);
  ASSERT_EQ(static_cast<int>(allowed.size()), NumRegularStatesForMoraCount(2));
  // L1 (低起式 with the down-pitch on the first mora of the phrase) does not
  // exist.
  EXPECT_FALSE(allowed[EncodeAccentLabel(/*phrase_start=*/true, 1,
                                         /*low_onset=*/true)]);
  for (std::size_t i = 0; i < allowed.size(); ++i) {
    if (i == EncodeAccentLabel(true, 1, true)) continue;
    EXPECT_TRUE(allowed[i]) << "index " << i;
  }
  // A low-onset continuation may still fall on its own first mora (e.g. the
  // "め" of ^Lあ >Lめ!), and H1 is allowed.
  EXPECT_TRUE(allowed[EncodeAccentLabel(false, 1, true)]);
  EXPECT_TRUE(allowed[EncodeAccentLabel(true, 1, false)]);
}

TEST(InitFeatureVectorsTest, SpecialMoraNucleusOnlyForKeihan) {
  // The nucleus on ん (^いん!ど), ー (^こー!ひー) and っ (^がっ!こー).
  for (const absl::string_view pron : {"いんど", "こーひー", "がっこー"}) {
    const std::vector<bool> tokyo =
        AllowedCandidates(pron, AccentSystem::kTokyo);
    const std::vector<bool> keihan =
        AllowedCandidates(pron, AccentSystem::kKeihan);
    for (const bool phrase_start : {false, true}) {
      EXPECT_FALSE(tokyo[EncodeAccentLabel(phrase_start, 2)]) << pron;
      EXPECT_TRUE(keihan[EncodeAccentLabel(phrase_start, 2)]) << pron;
      EXPECT_TRUE(keihan[EncodeAccentLabel(phrase_start, 2, true)]) << pron;
    }
  }
}

TEST(InitFeatureVectorsTest, KeihanRespectsPhraseBeginRule) {
  const std::vector<bool> required = AllowedCandidates(
      "あめ", AccentSystem::kKeihan, JapaneseAccentPhraseBeginRule::kRequired);
  const std::vector<bool> forbidden = AllowedCandidates(
      "あめ", AccentSystem::kKeihan, JapaneseAccentPhraseBeginRule::kForbidden);
  for (std::size_t i = 0; i < required.size(); ++i) {
    if (!DecodeAccentPhraseStart(i)) EXPECT_FALSE(required[i]) << i;
    if (DecodeAccentPhraseStart(i)) EXPECT_FALSE(forbidden[i]) << i;
  }
  EXPECT_TRUE(required[EncodeAccentLabel(true, 0, true)]);
  EXPECT_TRUE(forbidden[EncodeAccentLabel(false, 0, true)]);
}

TEST(AccentLabelFeatureKeyTest, LowOnsetOnlyAddsL) {
  const auto key = [](bool phrase_start, int type, bool low_onset) {
    std::string out;
    internal::AppendAccentLabelFeatureKeyPrefix(
        EncodeAccentLabel(phrase_start, type, low_onset), /*num_moras=*/2,
        &out);
    return out;
  };
  // Tokyo-type keys are unchanged.
  EXPECT_EQ(key(true, 0, false), "AL:^0:");
  EXPECT_EQ(key(false, 0, false), "AL:0:");
  EXPECT_EQ(key(true, 2, false), "AL:^-1:");
  EXPECT_EQ(key(false, 1, false), "AL:-2:");
  // Low onset (Keihan only).
  EXPECT_EQ(key(true, 0, true), "AL:^L0:");
  EXPECT_EQ(key(false, 0, true), "AL:L0:");
  EXPECT_EQ(key(true, 2, true), "AL:^L-1:");
}

constexpr KeihanLexicalAccent H(uint8_t type) {
  return {.low_onset = false, .type = type};
}
constexpr KeihanLexicalAccent L(uint8_t type) {
  return {.low_onset = true, .type = type};
}

KeihanLexicalAccents MakeKeihanLexAccents(
    std::initializer_list<KeihanLexicalAccent> accents) {
  KeihanLexicalAccents result;
  for (const KeihanLexicalAccent accent : accents) result.Add(accent);
  return result;
}

// Populates the accent label features of a one-word sentence and returns the
// node features (the keys without their `AL:<label>:` prefix), over all
// allowed labels.
std::set<std::string> NodeFeatures(AccentSystem accent_system,
                                   absl::string_view pron,
                                   absl::Span<const uint8_t> lex_accents,
                                   const KeihanLexicalAccents& keihan) {
  subako_nlp::MutableFeatureIndexer fi(
      subako_nlp::FeatureIndexerHashFunction::XXHASH32);
  const auto config_fbb = MakeConfig(accent_system);
  const JapaneseAccentFeatureExtractor fe(&fi, GetConfig(config_fbb),
                                          /*suffix_word_verbalizer=*/nullptr);
  JapaneseLatticeMecari lattice(/*debug=*/true);
  CHECK_OK(lattice.SetText(pron));
  Node node(pron);
  node.set_prons({{pron}});
  node.subnodes[0].set_pron(pron);
  node.subnodes[0].set_lex_accent_type(lex_accents);
  node.subnodes[0].set_keihan_lex_accents(keihan);
  const std::vector<Node*> nodes = {&node};
  CHECK_OK(fe.PopulateAccentLabelFeatures(&lattice, nodes));

  std::set<std::string> features;
  const AccentLabel& label = *node.subnodes[0].accent_label;
  for (const auto& debug_features : label.debug_feature_vectors()) {
    for (const auto& debug_feature : debug_features) {
      absl::string_view key = debug_feature.key;
      CHECK(absl::ConsumePrefix(&key, "AL:"));
      key.remove_prefix(key.find(':') + 1);
      features.emplace(key);
    }
  }
  CHECK(!features.empty());
  return features;
}

std::set<std::string> WithoutKeihanFeatures(std::set<std::string> features) {
  std::erase_if(features, [](const std::string& feature) {
    return absl::StrContains(feature, "KL:");
  });
  return features;
}

// Keihan-type lexical accents (`KL:`) mirror the Tokyo-type ones (`LA:` and
// `NM:<n>_LEX:<t>`, alone and with the neighbouring prons), with the register
// in the value, plus the register alone.
TEST(KeihanLexicalAccentFeaturesTest, MirrorTokyoLexicalAccentFeatures) {
  const uint8_t lex[] = {1};
  const std::set<std::string> features = NodeFeatures(
      AccentSystem::kKeihan, "あめ", lex, MakeKeihanLexAccents({L(2)}));
  // Tokyo-type aType 1 of 2 moras.
  EXPECT_THAT(features, IsSupersetOf({"LA:-2_あめ", "NM:2_LEX:1"}));
  // Keihan-type L2 of 2 moras: register, nucleus on the last mora.
  EXPECT_THAT(features, IsSupersetOf({"KL:L", "KL:L-1", "NM:2_KL:L2"}));
  EXPECT_THAT(features, Contains(StartsWith("NM:2_LEX:1_PL1:")));
  EXPECT_THAT(features, Contains(StartsWith("NM:2_LEX:1_PR1:")));
  EXPECT_THAT(features, Contains(StartsWith("NM:2_KL:L2_PL1:")));
  EXPECT_THAT(features, Contains(StartsWith("NM:2_KL:L2_PR1:")));

  // Positions: none, last, penultimate and antepenultimate mora, as `LA:`.
  const std::set<std::string> four =
      NodeFeatures(AccentSystem::kKeihan, "あいうえ", {},
                   MakeKeihanLexAccents({H(0), L(2), H(3), H(4)}));
  EXPECT_THAT(four, IsSupersetOf({"KL:H", "KL:L", "KL:H0", "KL:H-1",
                                  "KL:H-2_うえ", "KL:L-3_いう", "NM:4_KL:H0",
                                  "NM:4_KL:L2", "NM:4_KL:H3", "NM:4_KL:H4"}));
  // Types beyond the pron are skipped, as `NM:<n>_LEX:<t>`.
  const std::set<std::string> beyond = NodeFeatures(
      AccentSystem::kKeihan, "あめ", {}, MakeKeihanLexAccents({H(3)}));
  EXPECT_THAT(beyond, Not(Contains(HasSubstr("KL:H3"))));

  // The Tokyo-type features are the same with or without Keihan-type ones.
  EXPECT_EQ(WithoutKeihanFeatures(features),
            NodeFeatures(AccentSystem::kKeihan, "あめ", lex, {}));
}

// Tokyo-type models never get `KL:` features, even from a Keihan-type
// lexicon, and their features are unchanged.
TEST(KeihanLexicalAccentFeaturesTest, NoneInTokyoMode) {
  const uint8_t lex[] = {1};
  const std::set<std::string> tokyo = NodeFeatures(
      AccentSystem::kTokyo, "あめ", lex, MakeKeihanLexAccents({L(2)}));
  EXPECT_THAT(tokyo, Not(Contains(HasSubstr("KL:"))));
  EXPECT_THAT(tokyo, IsSupersetOf({"LA:-2_あめ", "NM:2_LEX:1"}));
  EXPECT_EQ(tokyo, NodeFeatures(AccentSystem::kTokyo, "あめ", lex, {}));
}

TEST(KeihanLexicalAccentFeaturesTest, EdgeFeatures) {
  using FE = JapaneseAccentFeatureExtractor;
  Node node0("あ");
  node0.set_prons({{"あ"}});
  const uint8_t lex0[] = {1};
  node0.subnodes[0].set_lex_accent_type(absl::MakeConstSpan(lex0));
  node0.subnodes[0].set_keihan_lex_accents(MakeKeihanLexAccents({H(1)}));

  Node node1("あめ");
  node1.set_prons({{"あめ"}});
  const uint8_t lex1[] = {1};
  node1.subnodes[0].set_lex_accent_type(absl::MakeConstSpan(lex1));
  node1.subnodes[0].set_keihan_lex_accents(MakeKeihanLexAccents({H(0), L(2)}));

  const JapaneseAccentState from(/*phrase_start=*/true, /*type=*/1);
  const JapaneseAccentState to(/*phrase_start=*/true, /*type=*/2,
                               /*is_after_down_pitch=*/false,
                               /*low_onset=*/true);
  FE::EdgeFeatures ef;
  FE::ExtractEdgeFeatures(node0.subnodes[0], from, node1.subnodes[0], to, ef,
                          AccentSystem::kKeihan);
  const std::string tokyo_lex =
      absl::StrCat("1/1/", from.id(), ":2/1/", to.id());
  EXPECT_THAT(
      ef,
      IsSupersetOf({tokyo_lex,
                    absl::StrCat("KL:1/H1/", from.id(), ":2/H0/", to.id()),
                    absl::StrCat("KL:1/H1/", from.id(), ":2/L2/", to.id())}));
  EXPECT_EQ(ef.size(), 5);

  // Tokyo mode (also the default): as before.
  FE::ExtractEdgeFeatures(node0.subnodes[0], from, node1.subnodes[0], to, ef,
                          AccentSystem::kTokyo);
  EXPECT_THAT(ef, Not(Contains(HasSubstr("KL:"))));
  EXPECT_THAT(ef, Contains(tokyo_lex));
  EXPECT_EQ(ef.size(), 3);
  FE::ExtractEdgeFeatures(node0.subnodes[0], from, node1.subnodes[0], to, ef);
  EXPECT_EQ(ef.size(), 3);

  // Both subnodes need Keihan-type accents.
  node0.subnodes[0].set_keihan_lex_accents({});
  FE::ExtractEdgeFeatures(node0.subnodes[0], from, node1.subnodes[0], to, ef,
                          AccentSystem::kKeihan);
  EXPECT_THAT(ef, Not(Contains(HasSubstr("KL:"))));
}

}  // namespace
}  // namespace mecari
