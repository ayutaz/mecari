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

#ifndef MECARI_LATTICE_VIZ_H_
#define MECARI_LATTICE_VIZ_H_

#include <concepts>
#include <initializer_list>
#include <iterator>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/flat_hash_map.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/base_japanese_lattice.h"
#include "mecari/base_japanese_node.h"
#include "mecari/special_prons.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/text_lattice/lattice_viz.h"
#include "subako_nlp/text_lattice/text_lattice.h"

namespace mecari {

// Forward generic LatticeToVizOptions from subako_nlp.
template <typename LatticeT>
using LatticeToVizOptions = subako_nlp::LatticeToVizOptions<LatticeT>;

namespace lattice_viz_internal {

inline std::string DebugFeaturesAndScoresTooltip(
    const subako_nlp::DebugFeatureVector& dfvec) {
  std::string result;
  if (dfvec.empty()) return result;

  // Sort by score and skip unindexed features.
  std::vector<int> order;
  order.reserve(dfvec.size());
  for (int i = 0; i < dfvec.size(); ++i) {
    if (dfvec[i].index != subako_nlp::IndexedFloatFeature::kInvalidIndex) {
      order.push_back(i);
    }
  }
  if (order.empty()) return result;
  absl::c_sort(order,
               [&](int a, int b) { return dfvec[b].score < dfvec[a].score; });

  const auto debug_feature = [&](const subako_nlp::DebugFeature& df) {
    absl::StrAppendFormat(&result, "%.2f\t%s\t%s\t%d", df.score, df.key,
                          absl::StrCat(df.value), df.index);
  };
  for (int i = 0; i < order.size() - 1; ++i) {
    debug_feature(dfvec[order[i]]);
    result += '\n';
  }
  debug_feature(dfvec[order.back()]);
  return result;
}

template <typename SubNodeT>
void PrintSubNodePron(std::string* out, const SubNodeT& subnode) {
  PrintPron(out, subnode);

  if constexpr (std::is_base_of_v<BaseJapaneseSubNode, SubNodeT>) {
    const auto accent = subnode.accent();
    if (accent.has_value()) PrintAccentDebugString(out, *accent);
  }
}

}  // namespace lattice_viz_internal

template <BaseJapaneseNodeConcept NodeT>
std::string DefaultNodeLabel(const NodeT& node) {
  std::string result;

  std::string pron = absl::StrJoin(
      node.subnodes, " ", [](std::string* out, const auto& subnode) {
        lattice_viz_internal::PrintSubNodePron(out, subnode);
      });
  if (!pron.empty()) {
    result = pron;
  } else {
    result = std::string(node.surface());
  }

  if (absl::c_any_of(node.subnodes, [](const auto& subnode) {
        return !subnode.spelling().empty();
      })) {
    absl::StrAppend(
        &result, "\n",
        absl::StrJoin(
            node.subnodes, " ", [](std::string* out, const auto& subnode) {
              absl::StrAppend(
                  out,
                  !subnode.spelling().empty()
                      ? subnode.spelling()
                      : (!IsSpecialPron(subnode.pron()) ? subnode.pron() : ""));
            }));
  }

  if (result.empty()) {
    result = absl::StrCat("[", node.begin(), ",", node.end(), ")");
  }

  // Tags (semiotic type, ASWD, LSEQ, etc.)
  std::vector<absl::string_view> tags;
  if (node.has_semiotic_type()) {
    tags.push_back(node.semiotic_type_string());
  }
  if (node.has_attribute(NodeT::ASWD)) tags.push_back("ASWD");
  if (node.has_attribute(NodeT::LSEQ)) tags.push_back("LSEQ");
  if (node.has_attribute(NodeT::COUNTER_SANDHI_SUF)) {
    tags.push_back("COUNTER_SANDHI_SUF");
  }
  if (node.has_attribute(NodeT::COUNTER_SANDHI_NUM)) {
    tags.push_back("COUNTER_SANDHI_NUM");
  }
  if (!tags.empty()) {
    absl::StrAppend(&result, "\n", absl::StrJoin(tags, " "));
  }

  // Scores / IDs
  if constexpr (requires {
                  node.lid;
                  node.score;
                  node.rid;
                }) {
    absl::StrAppend(&result, "\n", node.lid, " ", node.score, " ", node.rid);
  } else if constexpr (requires { node.score; }) {
    if constexpr (std::floating_point<decltype(node.score)>) {
      absl::StrAppendFormat(&result, "\n%.2f", node.score);
    } else {
      absl::StrAppend(&result, "\n", node.score);
    }
  }

  return result;
}

template <typename LatticeT, BaseJapaneseNodeConcept NodeT>
std::string DefaultNodeLabel(const LatticeT& lattice, const NodeT& node) {
  if (&node == lattice.bos_node()) return "BOS";
  if (&node == lattice.eos_node()) return "EOS";
  return DefaultNodeLabel(node);
}

template <BaseJapaneseNodeConcept NodeT>
std::string DefaultNodeTooltip(const NodeT& node) {
  std::string result = subako_nlp::DefaultNodeTooltip(node);
  if constexpr (requires { node.feature_vector; }) {
    if (!node.feature_vector.empty()) {
      absl::StrAppend(&result, "\nFeatures:\n",
                      subako_nlp::ToString(node.feature_vector));
    }
  } else if constexpr (requires {
                         node.lid;
                         node.rid;
                       }) {
    if (node.lid != 0) absl::StrAppend(&result, "\nlid: ", node.lid);
    if (node.rid != 0) absl::StrAppend(&result, "\nrid: ", node.rid);
  }
  return result;
}

template <typename LatticeT, BaseJapaneseNodeConcept NodeT>
std::string DefaultNodeTooltip(const LatticeT& lattice, const NodeT& node) {
  if constexpr (requires { lattice.debug_feature_vector(&node); }) {
    if (const auto* dfvec = lattice.debug_feature_vector(&node);
        dfvec != nullptr) {
      if (std::string features =
              lattice_viz_internal::DebugFeaturesAndScoresTooltip(*dfvec);
          !features.empty()) {
        return absl::StrCat(subako_nlp::DefaultNodeTooltip(node),
                            "\nFeatures:\n", features);
      }
    }
  }
  return DefaultNodeTooltip(node);
}

inline constexpr struct IsNodeDisplayedAsAllowedForAlignmentFailureFn {
  template <typename LatticeT>
  bool operator()(const LatticeT& lattice,
                  const typename LatticeT::value_type& node) const {
    using NodeT = typename LatticeT::value_type;

    // Display partially aligned nodes as allowed, to ease debugging.
    if (node.has_attribute(NodeT::PARTIALLY_ALIGNED_NODE)) return true;

    // Display passthrough nodes as disallowed if they are not connected to any
    // allowed node on the left, to ease debugging.
    const bool allowed_by_default = lattice.IsNodeAllowed(&node);
    if (allowed_by_default && node.has_attribute(NodeT::PASSTHROUGH_NODE) &&
        absl::c_all_of(lattice.prev_nodes(&node),
                       [&lattice](const NodeT* prev) {
                         return prev->has_attribute(NodeT::INVALID_NODE) ||
                                !lattice.IsNodeAllowed(prev);
                       })) {
      return false;
    }
    return allowed_by_default;
  }
} IsNodeDisplayedAsAllowedForAlignmentFailure;

template <BaseJapaneseNodeConcept NodeT>
std::vector<std::string> DefaultNodeCssClasses(const NodeT& node) {
  std::vector<std::string> css_classes;
  if (node.has_semiotic_type()) {
    css_classes.push_back("semiotic");
  }
  if (node.has_attribute(NodeT::ANNOTATION_INSERTED)) {
    css_classes.push_back("annotation-inserted");
  }
  if (node.has_attribute(NodeT::UNK_NODE)) {
    css_classes.push_back("unk");
  }
  return css_classes;
}

// Converts a TextLattice and its best path to compact JSON format with
// Mecari-specific defaults for node labels, tooltips, CSS classes, and node
// box styles.
template <typename LatticeT>
  requires std::derived_from<LatticeT, subako_nlp::ReadOnlyTextLattice<
                                           typename LatticeT::value_type>> &&
           BaseJapaneseNodeConcept<typename LatticeT::value_type>
std::string LatticeToVizJson(
    const LatticeT& lattice,
    absl::Span<const typename LatticeT::value_type* const> best_path,
    LatticeToVizOptions<LatticeT> options = {}) {
  using NodeT = typename LatticeT::value_type;

  const absl::flat_hash_map<std::string, std::string> kDefaultNodeBoxStyles = {
      {"semiotic", "fill: #e8f5e9; stroke: #34a853;"},
      {"annotation-inserted", "fill: #ffebee; stroke: #ea4335;"},
      {"unk", "fill: #fffde7; stroke: #fbbc04;"},
  };
  for (const auto& [cls, style] : kDefaultNodeBoxStyles) {
    options.node_box_styles.try_emplace(cls, style);
  }

  if (!options.node_label.has_value()) {
    options.node_label = [](const NodeT& node) {
      return mecari::DefaultNodeLabel(node);
    };
  }
  if (!options.node_tooltip.has_value()) {
    options.node_tooltip = [&lattice](const NodeT& node) {
      return mecari::DefaultNodeTooltip(lattice, node);
    };
  }
  if (!options.node_css_classes.has_value()) {
    options.node_css_classes = [](const NodeT& node) {
      return mecari::DefaultNodeCssClasses(node);
    };
  } else {
    auto user_css = std::move(*options.node_css_classes);
    options.node_css_classes = [user_css =
                                    std::move(user_css)](const NodeT& node) {
      std::vector<std::string> classes = mecari::DefaultNodeCssClasses(node);
      std::vector<std::string> extra = user_css(node);
      classes.insert(classes.end(), std::make_move_iterator(extra.begin()),
                     std::make_move_iterator(extra.end()));
      return classes;
    };
  }

  return subako_nlp::LatticeToVizJson(lattice, best_path, std::move(options));
}

template <typename LatticeT>
  requires std::derived_from<LatticeT, subako_nlp::ReadOnlyTextLattice<
                                           typename LatticeT::value_type>> &&
           BaseJapaneseNodeConcept<typename LatticeT::value_type>
std::string LatticeToVizJson(const LatticeT& lattice,
                             LatticeToVizOptions<LatticeT> options = {}) {
  return LatticeToVizJson(
      lattice, absl::Span<const typename LatticeT::value_type* const>{},
      std::move(options));
}

}  // namespace mecari

#endif  // MECARI_LATTICE_VIZ_H_
