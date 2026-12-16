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

#include "mecari/pitch_accent/accent_trellis_viz.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "absl/base/attributes.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/base_japanese_node.h"
#include "mecari/japanese_moras.h"
#include "mecari/japanese_node_debug.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/pitch_accent/accent_label.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor_config.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "mecari/pitch_accent/japanese_accent_state.h"
#include "mecari/pitch_accent/japanese_analyzer_with_linear_accent_scorer.h"
#include "mecari/pitch_accent/japanese_linear_accent_diagnostics.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.h"
#include "subako_nlp/text_lattice/lattice_viz.h"
#include "subako_nlp/text_lattice/text_lattice.h"
#include "subako_nlp/text_lattice/text_lattice_node.h"
#include "subako_nlp/unicode/utf8_decode.h"

namespace mecari {
namespace {

struct AccentTrellisNode
    : public subako_nlp::TextLatticeNodeWithPrevConstraints<> {
  const JapaneseNodeMecari::value_type* subnode = nullptr;
  const JapaneseNodeMecari::value_type* first_null = nullptr;
  const JapaneseNodeMecari::value_type* last_null = nullptr;
  JapaneseAccentState state;
  size_t fv_index = 0;
  float emission_score = 0.0f;
  float score = 0.0f;
  const AccentTrellisNode* best_prev = nullptr;
  bool is_allowed = true;

  ABSL_ATTRIBUTE_REINITIALIZES
  void Clear() {
    subako_nlp::TextLatticeNodeWithPrevConstraints<>::Clear();
    subnode = nullptr;
    first_null = nullptr;
    last_null = nullptr;
    fv_index = 0;
    emission_score = 0.0f;
    score = 0.0f;
    best_prev = nullptr;
    is_allowed = true;
  }
};

class AccentTrellisLattice
    : public subako_nlp::TextLatticeWithPrevConstraints<AccentTrellisLattice,
                                                        AccentTrellisNode> {
 public:
  bool IsNodeAllowed(const AccentTrellisNode* node) const {
    return node->is_allowed;
  }
};

std::string MakeNodeLabel(const AccentTrellisNode& n) {
  std::string label = absl::StrCat(
      SubNodeAccentDebugString(
          *n.subnode, JapaneseAccentLabel{n.state.phrase_start(),
                                          n.state.type(), n.state.low_onset()}),
      " (", n.state.FormatDescription(), ")");
  if (n.best_prev == nullptr) {
    absl::StrAppendFormat(&label, "\n%.2f", n.emission_score);
  } else {
    absl::StrAppendFormat(&label, "\n%.2f (Σ %.2f)", n.emission_score, n.score);
  }
  return label;
}

std::string MakeNodeTooltip(const AccentTrellisNode& n) {
  std::string tooltip;
  PrintPron(&tooltip, *n.subnode);
  absl::StrAppendFormat(
      &tooltip, " [state %d (%s)]\nemission: %.2f\ncumulative: %.2f",
      n.state.id(), n.state.FormatDescription(), n.emission_score, n.score);
  const auto oracle = n.subnode->oracle_accent();
  if (oracle.has_value()) {
    absl::StrAppend(&tooltip, "\noracle: ");
    PrintAccentDebugString(&tooltip, *oracle);
  }
  const auto& dfvecs = n.subnode->accent_label->debug_feature_vectors();
  if (n.fv_index < dfvecs.size()) {
    const std::string df_str =
        AccentFeaturesAndScoresDiagnostics(dfvecs[n.fv_index]);
    if (!df_str.empty()) {
      absl::StrAppend(&tooltip, "\n\n", df_str);
    }
  }
  return tooltip;
}

}  // namespace

absl::StatusOr<std::string> AccentTrellisToVizJson(
    absl::Span<const JapaneseNodeMecari* const> nodes,
    const JapaneseAccentFeatureExtractor* accent_feature_extractor) {
  using NodeT = JapaneseNodeMecari;
  using SubNodeT = NodeT::value_type;
  using ::subako_nlp::IndexedFloatFeature;

  ABSL_ASSIGN_OR_RETURN(auto trellis,
                        BuildAccentViterbiTrellis</*kForViz=*/true>(
                            nodes, accent_feature_extractor));
  if (trellis.columns_size == 0) return "";

  std::string lattice_text;
  std::vector<std::pair<int, int>> col_spans;
  col_spans.reserve(trellis.columns_size);
  int current_cp = 0;
  for (size_t col_idx = 0; col_idx < trellis.columns_size; ++col_idx) {
    const auto& col = trellis.columns[col_idx];
    const NodeT& node = *col.node;
    const SubNodeT& subnode = *col.subnode;
    std::string col_header(GetJapaneseSubNodeSpellingOrPron(node, subnode));
    if (col_header.empty()) {
      col_header = std::string(subnode.pron());
    }
    for (char& c : col_header) {
      if (c == '\n' || c == '\r') c = ' ';
    }
    if (!subnode.lex_accent_type().empty()) {
      absl::StrAppend(&col_header, "_",
                      absl::StrJoin(subnode.lex_accent_type(), ","));
    }
    if (col_header.empty()) col_header = "?";
    ABSL_ASSIGN_OR_RETURN(const size_t cp_len,
                          subako_nlp::Utf8StrLen(col_header));
    absl::StrAppend(&lattice_text, col_header);
    col_spans.emplace_back(current_cp, current_cp + cp_len);
    current_cp += cp_len;
  }

  AccentTrellisLattice lattice;
  ABSL_RETURN_IF_ERROR(lattice.SetText(lattice_text));

  std::vector<std::vector<AccentTrellisNode*>> columns(trellis.columns_size);
  for (size_t col_idx = 0; col_idx < trellis.columns_size; ++col_idx) {
    const auto& col = trellis.columns[col_idx];
    const auto [col_begin_cp, col_end_cp] = col_spans[col_idx];
    auto& col_nodes = columns[col_idx];
    col_nodes.reserve(col.size);
    for (int i = 0; i < col.size; ++i) {
      const AccentViterbiVizState& vstate = trellis.states[col.offset + i];
      AccentTrellisNode* tnode = lattice.Insert(col_begin_cp, col_end_cp);
      tnode->subnode = col.subnode;
      tnode->first_null = col.first_null;
      tnode->last_null = col.last_null;
      tnode->state = vstate.state;
      tnode->fv_index = vstate.fv_index;
      tnode->emission_score = vstate.emission_score;
      tnode->score = vstate.score;
      tnode->is_allowed = vstate.is_allowed();
      if (col_idx > 0 && vstate.best_prev_state_index >= 0) {
        tnode->best_prev = columns[col_idx - 1][vstate.best_prev_state_index];
      }
      if (col_idx > 0) {
        const auto& prev_nodes = columns[col_idx - 1];
        for (const int prev_idx : vstate.valid_prev_state_indices) {
          lattice.add_constraint(prev_nodes[prev_idx], tnode);
        }
      }
      col_nodes.push_back(tnode);
    }
  }

  std::vector<const AccentTrellisNode*> best_path(columns.size(), nullptr);
  if (trellis.best_final_state_index >= 0) {
    const AccentTrellisNode* curr =
        columns.back()[trellis.best_final_state_index];
    for (int c = static_cast<int>(columns.size()) - 1;
         c >= 0 && curr != nullptr; --c) {
      best_path[c] = curr;
      curr = curr->best_prev;
    }
  }

  const bool has_indexer = accent_feature_extractor != nullptr &&
                           accent_feature_extractor->indexer() != nullptr;
  const bool compute_edge_features =
      has_indexer && accent_feature_extractor->config() != nullptr &&
      accent_feature_extractor->config()->version() >= 2;

  auto compute_edge_score =
      [&](const SubNodeT& prev_subnode, JapaneseAccentState prev_state,
          const SubNodeT& curr_subnode, JapaneseAccentState curr_state,
          const SubNodeT* first_null_subnode, const SubNodeT* last_null_subnode,
          subako_nlp::DebugFeatureVector* edge_dfvec) -> float {
    if (!compute_edge_features) return 0.0f;
    if (edge_dfvec == nullptr) {
      if (first_null_subnode == nullptr) {
        return accent_feature_extractor->ScoreEdge(
            prev_subnode, LengthInMora(prev_subnode.pron()), prev_state,
            curr_subnode, LengthInMora(curr_subnode.pron()), curr_state);
      }
      return accent_feature_extractor->ScoreEdge(
                 prev_subnode, LengthInMora(prev_subnode.pron()), prev_state,
                 *first_null_subnode, LengthInMora(first_null_subnode->pron()),
                 JapaneseAccentState::Null()) +
             accent_feature_extractor->ScoreEdge(
                 *last_null_subnode, LengthInMora(last_null_subnode->pron()),
                 JapaneseAccentState::Null(), curr_subnode,
                 LengthInMora(curr_subnode.pron()), curr_state);
    }
    using FE = JapaneseAccentFeatureExtractor;
    FE::EdgeFeatures edge_features;
    const AccentSystem accent_system =
        accent_feature_extractor->accent_system();
    if (first_null_subnode == nullptr) {
      accent_feature_extractor->ExtractEdgeFeatures(
          prev_subnode, prev_state, curr_subnode, curr_state, edge_features,
          accent_system);
    } else {
      FE::EdgeFeatures temp;
      accent_feature_extractor->ExtractEdgeFeatures(
          prev_subnode, prev_state, *first_null_subnode,
          JapaneseAccentState::Null(), temp, accent_system);
      edge_features.insert(edge_features.end(), temp.begin(), temp.end());
      accent_feature_extractor->ExtractEdgeFeatures(
          *last_null_subnode, JapaneseAccentState::Null(), curr_subnode,
          curr_state, temp, accent_system);
      edge_features.insert(edge_features.end(), temp.begin(), temp.end());
    }
    edge_dfvec->reserve(edge_features.size());
    float edge_score = 0.0f;
    for (const std::string& feature : edge_features) {
      const auto tid = accent_feature_extractor->indexer()->id(feature);
      float weight = 0.0f;
      if (tid != IndexedFloatFeature::kInvalidIndex) {
        weight = accent_feature_extractor->indexer()->GetWeight(tid);
      }
      edge_score += weight;
      edge_dfvec->push_back(
          subako_nlp::DebugFeature{feature, 1.0f, tid, weight, 0});
    }
    return edge_score;
  };

  subako_nlp::LatticeToVizOptions<AccentTrellisLattice> options;
  options.node_label = &MakeNodeLabel;
  options.node_tooltip = &MakeNodeTooltip;
  options.edge_label = [&](const AccentTrellisNode& a,
                           const AccentTrellisNode& b) -> std::string {
    if (!compute_edge_features) return "";
    const float edge_score =
        compute_edge_score(*a.subnode, a.state, *b.subnode, b.state,
                           b.first_null, b.last_null, /*edge_dfvec=*/nullptr);
    return absl::StrFormat("%.2f", edge_score);
  };
  options.edge_tooltip = [&](const AccentTrellisNode& a,
                             const AccentTrellisNode& b) -> std::string {
    subako_nlp::DebugFeatureVector edge_dfvec;
    const float edge_score =
        compute_edge_score(*a.subnode, a.state, *b.subnode, b.state,
                           b.first_null, b.last_null, &edge_dfvec);
    const float cand = a.score + edge_score + b.emission_score;
    std::string edge_tooltip = absl::StrFormat(
        "edge transition [state %d (%s) -> state %d (%s)]: %.2f "
        "(cumulative: %.2f)",
        a.state.id(), a.state.FormatDescription(), b.state.id(),
        b.state.FormatDescription(), edge_score, cand);
    const std::string edge_df_str =
        AccentFeaturesAndScoresDiagnostics(edge_dfvec);
    if (!edge_df_str.empty()) {
      absl::StrAppend(&edge_tooltip, "\n", edge_df_str);
    }
    return edge_tooltip;
  };
  return subako_nlp::LatticeToVizJson(lattice, best_path, std::move(options));
}

}  // namespace mecari
