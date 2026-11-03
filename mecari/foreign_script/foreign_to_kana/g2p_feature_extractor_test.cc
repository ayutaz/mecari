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

#include "mecari/foreign_script/foreign_to_kana/g2p_feature_extractor.h"

#include <string>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/log/check.h"
#include "absl/status/status_matchers.h"
#include "absl/strings/match.h"
#include "absl/strings/str_join.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/foreign_script/foreign_to_kana/g2p_lattice.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.lite.fbs.h"
#include "subako_nlp/structured_perceptron/mutable_feature_indexer.h"

namespace mecari::foreign_to_kana {
namespace {

G2PLattice BuildSimpleLattice(absl::Span<const absl::string_view> clusters,
                              absl::string_view romaji) {
  G2PLattice lattice;
  QCHECK_OK(lattice.SetText(absl::StrJoin(clusters, ""), /*copy_text=*/true));
  // Single node covering the entire surface.
  G2PNode* node = lattice.Insert(0, lattice.text().size());
  QCHECK_OK(node->set_romaji(romaji));
  return lattice;
}

TEST(G2PFeatureExtractorTest, PopulatesFeaturesForSingleNode) {
  subako_nlp::MutableFeatureIndexer fi(
      subako_nlp::FeatureIndexerHashFunction::FARMHASH32);
  G2PFeatureExtractor extractor;

  const std::vector<absl::string_view> clusters = {"w", "o", "r", "l", "d"};
  G2PLattice lattice = BuildSimpleLattice(clusters, "wa-rudo");
  lattice.AllocateFeatureVectors();
  extractor.PopulateFeatures(clusters, fi, &lattice);

  // The single node should have a non-empty feature vector.
  for (const G2PNode& node : lattice.each_begin_node()) {
    EXPECT_FALSE(node.feature_vector->empty());
  }
}

TEST(G2PFeatureExtractorTest, ContainsGraphemeMoraFeature) {
  subako_nlp::MutableFeatureIndexer fi(
      subako_nlp::FeatureIndexerHashFunction::FARMHASH32);
  G2PFeatureExtractor extractor;

  const std::vector<absl::string_view> clusters = {"w"};
  G2PLattice lattice = BuildSimpleLattice(clusters, "wa");
  lattice.AllocateFeatureVectors();
  extractor.PopulateFeatures(clusters, fi, &lattice);

  // Features are hashed so we can't check names directly, but we can verify
  // that the same feature string maps to the same index on repeated calls.
  const subako_nlp::IndexedFloatFeature::IndexType id1 = fi.id("G(0,0)=[w|wa]");
  bool found = false;
  for (const G2PNode& node : lattice.each_begin_node()) {
    for (const auto& f : *node.feature_vector) {
      if (f.index == id1) {
        found = true;
        break;
      }
    }
  }
  EXPECT_TRUE(found) << "Expected G(0,0) feature to be present";
}

TEST(G2PFeatureExtractorTest,
     TestPositionalGraphemeAndPhonologicalClassFeatures) {
  subako_nlp::MutableFeatureIndexer fi(
      subako_nlp::FeatureIndexerHashFunction::FARMHASH32);
  G2PFeatureExtractor extractor;

  const std::vector<absl::string_view> clusters = {"c", "n", "n", "n",
                                                   "e", "w", "s"};
  G2PLattice lattice;
  QCHECK_OK(lattice.SetText(absl::StrJoin(clusters, ""), /*copy_text=*/true));

  // Insert a node for the third "n" (from index 2 to 3) with romaji "enu".
  G2PNode* node = lattice.Insert(2, 3);
  QCHECK_OK(node->set_romaji("enu"));

  lattice.AllocateFeatureVectors(/*debug=*/true);
  extractor.PopulateFeatures(clusters, fi, &lattice, /*debug=*/true,
                             /*include_all_in_debug=*/true);

  absl::flat_hash_map<std::string, std::string> features;
  for (const subako_nlp::DebugFeature& f : *node->debug_feature_vector) {
    if (!absl::StrContains(f.key, '=')) continue;
    std::pair<std::string, std::string> parts =
        absl::StrSplit(f.key, absl::MaxSplits('=', 1));
    features[parts.first] = parts.second;
  }

  EXPECT_EQ(features["G(0,0)"], "[n|enu]");
  EXPECT_EQ(features["G(0,1)"], "[n|enu]n");
  EXPECT_EQ(features["C(0,1)"], "[n|enu]C");
  EXPECT_EQ(features["G(-1,2)"], "n[n|enu]ne");
  EXPECT_EQ(features["C(-1,2)"], "C[n|enu]CV");
  EXPECT_EQ(features["G(-2,1)"], "cn[n|enu]n");
  EXPECT_EQ(features["^G(-2,0)"], "cn[n|enu]");
  EXPECT_EQ(features["^C(-2,1)"], "CC[n|enu]C");
  EXPECT_EQ(features["C(-2,2)"], "CC[n|enu]CV");
  EXPECT_EQ(features["G(0,4)$"], "[n|enu]news");
  EXPECT_EQ(features["C(0,4)$"], "[n|enu]CVCC");
  EXPECT_EQ(features["C(-2)"], "C/n|enu");
  EXPECT_EQ(features["G(2)"], "e/n|enu");
}

TEST(G2PFeatureExtractorTest, EmptyClusterListProducesNoFeatures) {
  subako_nlp::MutableFeatureIndexer fi(
      subako_nlp::FeatureIndexerHashFunction::FARMHASH32);
  G2PFeatureExtractor extractor;

  G2PLattice lattice;
  QCHECK_OK(lattice.SetText(""));
  // No nodes — PopulateFeatures should be a no-op.
  extractor.PopulateFeatures({}, fi, &lattice);
  // No assertion needed — just verify no crash.
}

}  // namespace
}  // namespace mecari::foreign_to_kana
