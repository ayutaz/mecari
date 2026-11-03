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

#include "mecari/foreign_script/foreign_to_kana/foreign_to_kana_viz.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "absl/strings/string_view.h"
#include "mecari/foreign_script/foreign_to_kana/foreign_to_kana.h"
#include "mecari/foreign_script/foreign_to_kana/g2p_lattice.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/text_lattice/lattice_viz.h"
#include "subako_nlp/unicode/grapheme_clusters.h"

namespace mecari::foreign_to_kana {
namespace {

std::string DebugFeaturesAndScoresTooltip(
    const subako_nlp::DebugFeatureVector& dfvec) {
  std::string result;
  if (dfvec.empty()) return result;

  std::vector<int> order;
  order.reserve(dfvec.size());
  for (int i = 0; i < dfvec.size(); ++i) {
    if (dfvec[i].index != -1) order.push_back(i);
  }
  if (order.empty()) return result;
  absl::c_sort(order,
               [&](int a, int b) { return dfvec[b].score < dfvec[a].score; });

  const auto debug_feature = [&](const subako_nlp::DebugFeature& df) {
    absl::StrAppendFormat(&result, "%.2f\t%s", df.score, df.key);
    if (df.value != 1.0f) absl::StrAppendFormat(&result, "\t%.2f", df.value);
  };
  for (int i = 0; i < order.size() - 1; ++i) {
    debug_feature(dfvec[order[i]]);
    result += '\n';
  }
  debug_feature(dfvec[order.back()]);
  return result;
}

std::string NodeTooltip(const G2PNode& node) {
  std::string header = absl::StrCat(node.surface(), " → ", node.romaji());
  if (node.debug_feature_vector != nullptr &&
      !node.debug_feature_vector->empty()) {
    std::string features =
        DebugFeaturesAndScoresTooltip(*node.debug_feature_vector);
    if (!features.empty()) {
      return absl::StrCat(header, "\n", features);
    }
  }
  return header;
}

}  // namespace

absl::StatusOr<std::string> GetLatticeJson(
    const ForeignToKanaConverter& converter, absl::string_view token) {
  ABSL_ASSIGN_OR_RETURN(std::string normalized_token, NormalizeSurface(token));
  ABSL_ASSIGN_OR_RETURN(auto grapheme_clusters,
                        subako_nlp::SplitGraphemeClusters(normalized_token));

  if (grapheme_clusters.empty()) return "";

  G2PLattice lattice;
  ABSL_RETURN_IF_ERROR(lattice.SetText(normalized_token));

  ABSL_RETURN_IF_ERROR(converter.PopulateAndScoreLattice(
      lattice, normalized_token, grapheme_clusters, /*debug=*/true));

  std::vector<G2PNode*> path = converter.Decode(lattice);

  uint32_t num_graphemes = converter.vocabulary_.num_spellings();
  DirectEdgeScorer edge_scorer{converter.grapheme_edge_weights_, num_graphemes};

  subako_nlp::LatticeToVizOptions<G2PLattice> options;
  options.show_edge_labels = "hover";
  options.node_label = [](const G2PNode& node) {
    return absl::StrFormat("%s\n%.2f", node.romaji(), node.score);
  };
  options.node_tooltip = NodeTooltip;
  options.node_priority = [](const G2PNode& a, const G2PNode& b) {
    return a.score > b.score;
  };
  options.edge_label = [&edge_scorer](const G2PNode& lnode,
                                      const G2PNode& rnode) {
    float edge_score = edge_scorer(lnode, rnode) - rnode.score;
    return absl::StrFormat("%.2f", edge_score);
  };

  return subako_nlp::LatticeToVizJson(lattice, path, std::move(options));
}

}  // namespace mecari::foreign_to_kana
