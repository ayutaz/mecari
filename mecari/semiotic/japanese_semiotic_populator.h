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

#ifndef MECARI_SEMIOTIC_JAPANESE_SEMIOTIC_POPULATOR_H_
#define MECARI_SEMIOTIC_JAPANESE_SEMIOTIC_POPULATOR_H_

#include <cstddef>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_set.h"
#include "absl/strings/string_view.h"
#include "absl/strings/strip.h"
#include "absl/types/span.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/japanese_text_analysis.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_semiotic_type.h"
#include "mecari/span.h"
#include "mecari/text.h"

namespace mecari {

// Most semiotic populators do not need to know about the particular Lattice
// type. They can use this interface to avoid generifying over the Lattice type.
class SemioticPopulator {
 public:
  explicit SemioticPopulator(PronType pron_type) : pron_type_(pron_type) {}

  virtual ~SemioticPopulator() = default;

  virtual void AddOrUpdate(JapaneseSemioticType type, Span span,
                           absl::Span<const PronAndLexAccent> parts) = 0;

  virtual const Text& text() const = 0;
  virtual const JapaneseTextAnalysis& text_analysis() const = 0;

  PronType pron_type() const { return pron_type_; }

 private:
  PronType pron_type_;
};

template <typename LatticeT>
class SemioticLatticePopulator : public SemioticPopulator {
 public:
  using NodeT = typename LatticeT::value_type;

  SemioticLatticePopulator(LatticeT* lattice, PronType pron_type)
      : SemioticPopulator(pron_type), lattice_(*lattice) {}

  void AddOrUpdate(JapaneseSemioticType type, Span span,
                   absl::Span<const PronAndLexAccent> parts) final {
    const auto set_semiotic = [&, type, parts](NodeT* node) {
      node->semiotic_type = type;
      node->subnodes.reserve(parts.size());
      for (const auto& part : parts) {
        if (part.has_accent()) {
          node->add_pron(part.pron, part.spelling, {part.accent});
        } else {
          node->add_pron(part.pron, part.spelling);
        }
      }
      semiotic_spans_.emplace(node->begin(), node->end());
    };

    bool found = false;
    for (auto* n : lattice_.begin_nodes(span.begin_ws)) {
      if (n->end() == span.end && PronsEqIgnoreSegmentation(*n, parts) &&
          !n->has_semiotic_type()) {
        n->subnodes.clear();
        set_semiotic(n);
        found = true;
        // There may be multiple nodes with the same pron and surface (e.g. in
        // Mecab/Mozc compatibility mode), so we continue instead of breaking.
      }
    }
    if (!found) {
      auto* node = lattice_.Insert(span);
      set_semiotic(node);
      node->add_attribute(NodeT::UNK_NODE);
    }
  }

  const Text& text() const final { return lattice_.text(); }

  void MarkForDeletion(NodeT* node) { node->set_pron("*", {}); }

  void Finish() {
    absl::flat_hash_set<NodeT*> star_nodes;
    for (const auto [begin, end] : semiotic_spans_) {
      FindStarNodes(lattice_, begin, end, &star_nodes);
    }
    lattice_.DeleteNodes(
        std::vector<NodeT*>(star_nodes.begin(), star_nodes.end()));
    for (const auto [begin, end] : semiotic_spans_) {
      DeleteIncompleteNodes(begin, end, &lattice_);
    }
  }

  const JapaneseTextAnalysis& text_analysis() const final {
    return lattice_.text_analysis();
  }

  LatticeT* mutable_lattice() { return &lattice_; }

 private:
  // Finds all star nodes contained within [begin, end).
  static void FindStarNodes(const LatticeT& lattice, int begin, int end,
                            absl::flat_hash_set<NodeT*>* star_nodes) {
    for (auto& node : lattice.each_begin_node_in(begin, end)) {
      if (node.end() <= end && node.subnodes.size() == 1 &&
          node.subnodes[0].pron() == "*") {
        star_nodes->insert(&node);
      }
    }
  }

  // Delete all nodes in the span that do not have an adjacent node.
  static void DeleteIncompleteNodes(int begin, int end, LatticeT* lattice) {
    std::vector<NodeT*> to_delete;
    const auto delete_incomplete = [&](int begin_pos) {
      for (auto* node : lattice->begin_nodes(begin_pos)) {
        if (!(node->begin() == begin && node->end() == end) &&
            node->end() <= end &&
            (!lattice->has_prev_node(node) || !lattice->has_next_node(node))) {
          to_delete.push_back(node);
        }
      }
      if (!to_delete.empty()) {
        lattice->DeleteNodes(std::move(to_delete));
        to_delete.clear();
      }
    };
    for (int i = begin; i < end; ++i) delete_incomplete(i);
    for (int i = end - 1; i >= begin; --i) delete_incomplete(i);
  }

  static bool PronsEqIgnoreSegmentation(
      const NodeT& node, absl::Span<const PronAndLexAccent> parts) {
    std::size_t parts_len = 0;
    for (const auto& part : parts) parts_len += part.pron.size();
    if (parts_len != node.prons_size()) return false;
    if (node.subnodes.empty() && parts.empty()) return true;

    const std::size_t last_subnode = node.subnodes.size() - 1;
    const std::size_t last_part = parts.size() - 1;
    absl::string_view subnode_pron = node.subnodes[0].pron();
    absl::string_view part_pron = parts[0].pron;
    int cur_subnode = 0;
    int cur_part = 0;
    while (true) {
      if (subnode_pron.size() == part_pron.size()) {
        if (subnode_pron != part_pron) return false;
        if (cur_part == last_part || cur_subnode == last_subnode) {
          return cur_part == last_part && cur_subnode == last_subnode;
        }
        part_pron = parts[++cur_part].pron;
        subnode_pron = node.subnodes[++cur_subnode].pron();
      } else if (subnode_pron.size() > part_pron.size()) {
        if (!absl::ConsumePrefix(&subnode_pron, part_pron)) return false;
        if (cur_part == last_part) return false;
        part_pron = parts[++cur_part].pron;
      } else {
        if (!absl::ConsumePrefix(&part_pron, subnode_pron)) return false;
        if (cur_subnode == last_subnode) return false;
        subnode_pron = node.subnodes[++cur_subnode].pron();
      }
    }
    return true;
  }

  LatticeT& lattice_;
  absl::flat_hash_set<std::pair<int, int>> semiotic_spans_;
};

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_JAPANESE_SEMIOTIC_POPULATOR_H_
