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

#include "mecari/lattice_viz.h"

#include <string>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/types/span.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/analyzer_diagnostics.h"
#include "mecari/japanese_analyzer_linear.h"
#include "mecari/japanese_analyzer_linear_file_loader.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/semiotic/japanese_semiotic_type.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/text_lattice/text_lattice.h"

namespace mecari {
namespace {

using ::testing::HasSubstr;
using ::testing::Not;

TEST(LatticeVizTest, BasicLattice) {
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText("abc"));
  auto* n0 = lattice.Insert(0, 1);  // [0, 1) "a"
  lattice.Insert(0, 2);             // [0, 2) "ab"
  auto* n2 = lattice.Insert(1, 2);  // [1, 2) "b"
  auto* n3 = lattice.Insert(2, 3);  // [2, 3) "c"

  std::vector<JapaneseNodeMecari*> best_path = {n0, n2, n3};

  LatticeToVizOptions<JapaneseLatticeMecari> options;
  std::string json = LatticeToVizJson(lattice, best_path, options);

  // Compact JSON has no formatting spaces after colons.
  EXPECT_THAT(json, HasSubstr("\"text\":\"abc\""));
  // JapaneseLatticeMecari has no constraints, so it is automatically fully
  // connected.
  EXPECT_THAT(json, HasSubstr("\"fullyConnected\":true"));

  // Node verification
  EXPECT_THAT(json, HasSubstr("\"begin\":0,\"end\":1"));
  EXPECT_THAT(json, HasSubstr("\"begin\":1,\"end\":2"));
  EXPECT_THAT(json, HasSubstr("\"begin\":2,\"end\":3"));
  EXPECT_THAT(json, HasSubstr("\"cssClasses\":[\"selected\"]"));

  // Check BOS and EOS are not included as nodes
  EXPECT_THAT(json, Not(HasSubstr("\"label\":\"BOS\"")));
  EXPECT_THAT(json, Not(HasSubstr("\"label\":\"EOS\"")));

  // Selected edges are emitted in fully-connected mode.
  EXPECT_THAT(json, HasSubstr("\"from\":"));
  EXPECT_THAT(json, HasSubstr("\"to\":"));
}

TEST(LatticeVizTest, AutomaticallyDetectsNotFullyConnected) {
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText("abc"));
  auto* n0a = lattice.Insert(0, 1);
  lattice.Insert(0, 1);
  auto* n1 = lattice.Insert(1, 2);
  auto* n2 = lattice.Insert(2, 3);

  // Add constraint on n1 so it only accepts n0a, not n0b.
  lattice.add_constraint(n0a, n1);

  std::vector<JapaneseNodeMecari*> best_path = {n0a, n1, n2};
  std::string json = LatticeToVizJson(lattice, best_path);

  // Since not all nodes have full connectivity from the left, fullyConnected is
  // omitted.
  EXPECT_THAT(json, Not(HasSubstr("\"fullyConnected\"")));
  // In non-fully-connected mode, all valid edges are emitted.
  EXPECT_THAT(json, HasSubstr("\"edges\":["));
}

TEST(LatticeVizTest, CustomOptionsAndEscaping) {
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText("test \"quote\"\nnewline & 日本語"));
  auto* n0 = lattice.Insert(0, 4);

  LatticeToVizOptions<JapaneseLatticeMecari> options;
  options.show_edge_labels = "always";
  options.node_label = [](const JapaneseNodeMecari& node) {
    return "label \"with quotes\"\nand newline";
  };
  options.node_tooltip = [](const JapaneseNodeMecari& node) {
    return "tip \"1\" <2>";
  };

  std::string json = LatticeToVizJson(lattice, std::vector{n0}, options);

  EXPECT_THAT(json, HasSubstr("\"showEdgeLabels\":\"always\""));
  EXPECT_THAT(json, HasSubstr("\\\"quote\\\"\\nnewline"));
  EXPECT_THAT(json, HasSubstr("日本語"));
  EXPECT_THAT(
      json, HasSubstr("\"label\":\"label \\\"with quotes\\\"\\nand newline\""));
  EXPECT_THAT(json, HasSubstr("\"tooltip\":\"tip \\\"1\\\" <2>\""));
}

TEST(LatticeVizTest, MecariNodeDefaultCssClassesAndTags) {
  JapaneseLatticeMecari lattice(/*debug=*/true);
  ABSL_ASSERT_OK(lattice.SetText("東京都"));

  auto* n0 = lattice.Insert(0, 2);  // [0, 2)
  n0->add_pron("とうきょう", "東京");
  n0->semiotic_type = JapaneseSemioticType::INTEGER;

  auto* n1 = lattice.Insert(2, 3);  // [2, 3)
  n1->add_pron("と", "都");
  n1->add_attribute(JapaneseNodeMecari::ANNOTATION_INSERTED);
  n1->add_attribute(JapaneseNodeMecari::ASWD);

  auto* n2 = lattice.Insert(0, 3);
  n2->add_pron("とうきょうと", "東京都");
  n2->add_attribute(JapaneseNodeMecari::UNK_NODE);

  std::vector<JapaneseNodeMecari*> best_path = {n0, n1};

  LatticeToVizOptions<JapaneseLatticeMecari> options;
  options.node_css_classes = [](const JapaneseNodeMecari& node) {
    if (node.begin() == 0 && node.end() == 2) {
      return std::vector<std::string>{"custom-class"};
    }
    return std::vector<std::string>{};
  };

  std::string json = LatticeToVizJson(lattice, best_path, options);

  // n0 is selected, has semiotic type, and custom class
  EXPECT_THAT(json,
              HasSubstr("\"cssClasses\":[\"selected\",\"semiotic\",\"custom-"
                        "class\"]"));
  // n0 label should include semiotic type string
  EXPECT_THAT(json, HasSubstr("INTEGER"));

  // n1 is selected, has ANNOTATION_INSERTED and ASWD
  EXPECT_THAT(json, HasSubstr("\"cssClasses\":[\"selected\",\"annotation-"
                              "inserted\"]"));
  // n1 label should include ASWD tag
  EXPECT_THAT(json, HasSubstr("ASWD"));

  // n2 is not on best path, has UNK_NODE
  EXPECT_THAT(json, HasSubstr("\"cssClasses\":[\"unk\"]"));

  // Default nodeBoxStyles are populated
  EXPECT_THAT(json, HasSubstr("\"nodeBoxStyles\":{"));
  EXPECT_THAT(json,
              HasSubstr("\"semiotic\":\"fill: #e8f5e9; stroke: #34a853;\""));
}

TEST(LatticeVizTest, PopulatesDefaultNodeBoxStyles) {
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText("a"));
  lattice.Insert(0, 1);

  std::string json = LatticeToVizJson(lattice);
  EXPECT_THAT(json, HasSubstr("\"nodeBoxStyles\":{"));
  EXPECT_THAT(
      json,
      HasSubstr("\"annotation-inserted\":\"fill: #ffebee; stroke: #ea4335;\""));
  EXPECT_THAT(json,
              HasSubstr("\"semiotic\":\"fill: #e8f5e9; stroke: #34a853;\""));
  EXPECT_THAT(json, HasSubstr("\"unk\":\"fill: #fffde7; stroke: #fbbc04;\""));
}

TEST(LatticeVizTest, OverridesAndMergesNodeBoxStyles) {
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText("a"));
  lattice.Insert(0, 1);

  LatticeToVizOptions<JapaneseLatticeMecari> options;
  options.node_box_styles["semiotic"] = "fill: custom;";
  options.node_box_styles["custom-cls"] = "stroke: blue;";

  std::string json = LatticeToVizJson(lattice, options);
  EXPECT_THAT(json, HasSubstr("\"semiotic\":\"fill: custom;\""));
  EXPECT_THAT(json, HasSubstr("\"custom-cls\":\"stroke: blue;\""));
  EXPECT_THAT(
      json,
      HasSubstr("\"annotation-inserted\":\"fill: #ffebee; stroke: #ea4335;\""));
  EXPECT_THAT(json, HasSubstr("\"unk\":\"fill: #fffde7; stroke: #fbbc04;\""));
}

TEST(LatticeVizTest, CustomDisallowedNodeBoxStyle) {
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText("a"));
  lattice.Insert(0, 1);

  LatticeToVizOptions<JapaneseLatticeMecari> options;
  options.node_box_styles["disallowed"] = "fill: red;";

  std::string json = LatticeToVizJson(lattice, options);
  EXPECT_THAT(json, HasSubstr("\"disallowed\":\"fill: red;\""));
}

TEST(LatticeVizTest, IsNodeDisplayedAsAllowedForAlignmentFailureLogic) {
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText("abc"));
  lattice.set_annotation_mismatch_allowed(false);

  auto* n0 = lattice.Insert(0, 1);          // [0, 1) normal allowed
  auto* n1_invalid = lattice.Insert(0, 1);  // [0, 1) invalid
  n1_invalid->add_attribute(JapaneseNodeMecari::INVALID_NODE);

  EXPECT_TRUE(IsNodeDisplayedAsAllowedForAlignmentFailure(lattice, *n0));
  EXPECT_FALSE(
      IsNodeDisplayedAsAllowedForAlignmentFailure(lattice, *n1_invalid));

  // PARTIALLY_ALIGNED_NODE is displayed as allowed even if invalid.
  auto* n1_partial = lattice.Insert(0, 1);
  n1_partial->add_attribute(JapaneseNodeMecari::INVALID_NODE);
  n1_partial->add_attribute(JapaneseNodeMecari::PARTIALLY_ALIGNED_NODE);
  EXPECT_TRUE(
      IsNodeDisplayedAsAllowedForAlignmentFailure(lattice, *n1_partial));

  // PASSTHROUGH_NODE with only invalid/disallowed prev nodes is disallowed.
  auto* n2_passthrough = lattice.Insert(1, 2);
  n2_passthrough->add_attribute(JapaneseNodeMecari::PASSTHROUGH_NODE);
  // Initially, prev_nodes(&n2_passthrough) has {n0, n1_invalid, n1_partial}.
  // n0 is allowed, so n2_passthrough is allowed.
  EXPECT_TRUE(
      IsNodeDisplayedAsAllowedForAlignmentFailure(lattice, *n2_passthrough));

  // Now create a passthrough node connected only to invalid nodes.
  JapaneseLatticeMecari lattice2;
  ABSL_ASSERT_OK(lattice2.SetText("ab"));
  lattice2.set_annotation_mismatch_allowed(false);
  auto* prev_invalid = lattice2.Insert(0, 1);
  prev_invalid->add_attribute(JapaneseNodeMecari::INVALID_NODE);
  auto* passthrough = lattice2.Insert(1, 2);
  passthrough->add_attribute(JapaneseNodeMecari::PASSTHROUGH_NODE);
  EXPECT_FALSE(
      IsNodeDisplayedAsAllowedForAlignmentFailure(lattice2, *passthrough));
}

TEST(LatticeVizTest, AlignmentFailureWithCustomIsNodeAllowed) {
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText("ab"));
  lattice.set_annotation_mismatch_allowed(false);

  lattice.Insert(0, 1);                     // [0, 1) allowed
  auto* n1_invalid = lattice.Insert(0, 1);  // [0, 1) disallowed
  n1_invalid->add_attribute(JapaneseNodeMecari::INVALID_NODE);
  auto* n2_partial = lattice.Insert(0, 1);  // [0, 1) partially aligned
  n2_partial->add_attribute(JapaneseNodeMecari::INVALID_NODE);
  n2_partial->add_attribute(JapaneseNodeMecari::PARTIALLY_ALIGNED_NODE);
  lattice.Insert(1, 2);  // [1, 2) allowed

  // Using IsNodeDisplayedAsAllowedForAlignmentFailure as custom
  // is_node_allowed:
  LatticeToVizOptions<JapaneseLatticeMecari> options;
  options.is_node_allowed = mecari::IsNodeDisplayedAsAllowedForAlignmentFailure;
  std::string json = LatticeToVizJson(lattice, options);

  // n1_invalid has "disallowed" CSS class.
  EXPECT_THAT(json, HasSubstr("\"cssClasses\":[\"disallowed\"]"));

  // Check that edges touching n1_invalid have "disallowed" CSS class.
  EXPECT_THAT(json, HasSubstr("\"edges\":["));
  EXPECT_THAT(json, HasSubstr("\"cssClasses\":[\"disallowed\"]"));
}

TEST(LatticeVizTest, CustomIsNodeAllowedMergesUserCssClasses) {
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText("a"));
  lattice.set_annotation_mismatch_allowed(false);

  auto* n0 = lattice.Insert(0, 1);
  n0->add_attribute(JapaneseNodeMecari::INVALID_NODE);

  LatticeToVizOptions<JapaneseLatticeMecari> options;
  options.node_css_classes = [](const JapaneseNodeMecari&) {
    return std::vector<std::string>{"custom-node"};
  };
  options.is_node_allowed = mecari::IsNodeDisplayedAsAllowedForAlignmentFailure;

  std::string json = LatticeToVizJson(lattice, options);
  EXPECT_THAT(json,
              HasSubstr("\"cssClasses\":[\"disallowed\",\"custom-node\"]"));
}

TEST(LatticeVizTest, OptionsForwarding) {
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText("a"));
  auto* n0 = lattice.Insert(0, 1);

  LatticeToVizOptions<JapaneseLatticeMecari> options;
  options.node_css_classes = [](const JapaneseNodeMecari&) {
    return std::vector<std::string>{"speech-custom-node"};
  };

  // 3-arg overload with options.
  std::string json3 = LatticeToVizJson(lattice, std::vector{n0}, options);
  EXPECT_THAT(
      json3, HasSubstr("\"cssClasses\":[\"selected\",\"speech-custom-node\"]"));

  // 2-arg overload (lattice, options).
  std::string json2 = LatticeToVizJson(lattice, options);
  EXPECT_THAT(json2, HasSubstr("\"cssClasses\":[\"speech-custom-node\"]"));
}

TEST(LatticeVizTest, DisplaysNodeFeaturesInTooltip) {
  JapaneseLatticeMecari lattice(/*debug=*/true);
  ABSL_ASSERT_OK(lattice.SetText("ab"));

  auto* n0 = lattice.Insert(0, 1);
  subako_nlp::IndexedFloatFeature fvec0[] = {{10, 1.0f}, {20, 0.5f}};
  n0->feature_vector = absl::MakeSpan(fvec0);
  *lattice.mutable_debug_feature_vector(n0) = {
      {"low_feat", 0.5f, 20, 0.25f, 0},
      {"unindexed_feat", 1.0f, subako_nlp::IndexedFloatFeature::kInvalidIndex,
       9.0f, 0},
      {"high_feat", 1.0f, 10, 1.50f, 0},
  };

  auto* n1 = lattice.Insert(1, 2);
  subako_nlp::IndexedFloatFeature fvec1[] = {{30, 2.0f}};
  n1->feature_vector = absl::MakeSpan(fvec1);

  EXPECT_EQ(DefaultNodeTooltip(lattice, *n0),
            "begin: 0 end: 1\nFeatures:\n"
            "1.50\thigh_feat\t1\t10\n"
            "0.25\tlow_feat\t0.5\t20");
  EXPECT_EQ(DefaultNodeTooltip(*n0), "begin: 0 end: 1\nFeatures:\n10:1 20:0.5");
  EXPECT_EQ(DefaultNodeTooltip(lattice, *n1),
            "begin: 1 end: 2\nFeatures:\n30:2");

  std::string json = LatticeToVizJson(lattice);
  EXPECT_THAT(json, HasSubstr("\"tooltip\":\"begin: 0 end: 1\\nFeatures:\\n"
                              "1.50\\thigh_feat\\t1\\t10\\n"
                              "0.25\\tlow_feat\\t0.5\\t20\""));
  EXPECT_THAT(json, HasSubstr("\"tooltip\":\"begin: 1 end: 2\\nFeatures:\\n"
                              "30:2\""));
}

}  // namespace
}  // namespace mecari
