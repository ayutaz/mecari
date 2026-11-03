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

#ifndef MECARI_BASE_JAPANESE_LATTICE_H_
#define MECARI_BASE_JAPANESE_LATTICE_H_

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/check.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/analyzer_diagnostics.h"
#include "mecari/base_japanese_node.h"
#include "mecari/japanese_text_analysis.h"
#include "mecari/path_constraint.h"
#include "mecari/span.h"
#include "mecari/util.h"
#include "subako_nlp/mallocator/mallocator.h"
#include "subako_nlp/text_lattice/text_lattice.h"
#include "subako_nlp/text_lattice/text_lattice_node.h"

namespace mecari {

template <typename NodeT>
using BaseJapaneseLatticeAllocator = ::subako_nlp::MAllocator<
    ::subako_nlp::mallocator::AllocT<NodeT, 512>,
    ::subako_nlp::mallocator::AllocT<char, 16384 * 16>,
    ::subako_nlp::mallocator::AllocT<
        subako_nlp::TextLatticeNodePrevConstraintsVector, 8>>;

template <typename T>
concept BaseJapaneseNodeConcept = requires(T* t) {
  []<typename SubNodeT, typename Base>(BaseJapaneseNode<SubNodeT, Base>*) {}(t);
};

// Japanese lattice implementation extending TextLatticeWithPrevConstraints
// with:
// * O(1) access to longest begin/end nodes at a position.
// * Support for boundary and path constraints.
// * White-space handling: no whitespace nodes, node whitespace is leading.
// * Semiotic node helper methods (`HasSemioticNodeEndAt` etc).
// * More methods delegating to text().
template <typename SelfT, typename NodeT, typename AllocatorT>
  requires BaseJapaneseNodeConcept<NodeT>
class BaseJapaneseLattice
    : public ::subako_nlp::TextLatticeWithPrevConstraints<SelfT, NodeT,
                                                          AllocatorT> {
 public:
  using BaseLatticeT =
      ::subako_nlp::TextLatticeWithPrevConstraints<SelfT, NodeT, AllocatorT>;
  using typename BaseLatticeT::allocator_type;
  using typename BaseLatticeT::value_type;

  // Allow `TextLattice` to call protected methods here.
  friend BaseLatticeT;

  explicit BaseJapaneseLattice(bool debug = false)
      : BaseLatticeT(), debug_(debug) {}
  virtual ~BaseJapaneseLattice() = default;

  // The lattice is moveable but not copyable.
  // It cannot be copyable, because it may own the allocator.
  BaseJapaneseLattice(const BaseJapaneseLattice&) = delete;
  BaseJapaneseLattice& operator=(const BaseJapaneseLattice&) = delete;
  BaseJapaneseLattice(BaseJapaneseLattice&&) noexcept = default;
  BaseJapaneseLattice& operator=(BaseJapaneseLattice&&) noexcept = default;

  // Whether the node is allowed to appear in the path under the current
  // decoding constraints: `annotation_mismatch_allowed` and
  // `annotation_inserted_allowed`.
  bool IsNodeAllowed(const NodeT* node) const {
    return !(
        (!annotation_mismatch_allowed_ && node->is_annotation_mismatch()) ||
        (!annotation_inserted_allowed_ && node->is_annotation_inserted()));
  }

  void ClearSettings() {
    annotation_mismatch_allowed_ = false;
    annotation_inserted_allowed_ = true;
    sentence_path_constraint_ = SentencePathConstraint();
  }

  // Decoding settings:

  // Whether `Decode` is allowed to match nodes that do not match input
  // constraints.
  bool annotation_mismatch_allowed() const {
    return annotation_mismatch_allowed_;
  }

  // Sets whether `Decode` is allowed to match nodes that do not match input
  // constraints.
  void set_annotation_mismatch_allowed(bool value) {
    annotation_mismatch_allowed_ = value;
  }

  // Whether to allow annotation-inserted nodes when decoding.
  void set_annotation_inserted_allowed(bool value) {
    annotation_inserted_allowed_ = value;
  }

  const SentencePathConstraint& sentence_path_constraint() const {
    return sentence_path_constraint_;
  }

  void set_sentence_path_constraint(SentencePathConstraint&& constraint) {
    sentence_path_constraint_ = std::move(constraint);
  }

  absl::Status SetText(absl::string_view text, bool copy_text = false,
                       AnalyzerDiagnostics* diagnostics = nullptr) {
    DCHECK(text.empty() ||
           text.size() == mecari_util::StripTrailingWhitespace(text).size())
        << "Lattice text must not contain trailing spaces: [" << text << "]";
    ABSL_RETURN_IF_ERROR(BaseLatticeT::SetText(text, copy_text));
    const std::size_t len = this->size();
    longest_begin_node_.resize(len + 1);
    longest_end_node_.resize(len + 1);
    longest_end_node_[0] = this->bos_node();
    longest_begin_node_[len] = this->eos_node();
    return AnalyzeJapaneseText(this->text_, &text_analysis_, diagnostics);
  }

  // Returns true if sentence is set.
  bool IsAvailable() const { return !this->end_nodes_.empty(); }

  // Returns the longest (surface) starting at `index`.
  // Uses as a contextual feature of the node at `index`.
  const NodeT* longest_begin_node(int index) const {
    return longest_begin_node_[index];
  }

  // Returns the longest (surface) ending at `index`.
  // Uses as a contextual feature of the node at `index`.
  const NodeT* longest_end_node(int index) const {
    return longest_end_node_[index];
  }

  // Whether the character at index is Unicode whitespace.
  bool is_whitespace(int index) const {
    return text_analysis_.char_categories.is_whitespace(index);
  }

  // Returns true if the node covers a span that begins with whitespace.
  bool has_leading_whitespace(const NodeT& node) {
    return text_analysis_.char_categories.is_whitespace(node.begin());
  }

  // Returns the substring at the span of [begin, end) in UTF-8.
  // `begin` is a code point index (not a UTF-8 byte index).
  absl::string_view slice(int begin, int end) const {
    return this->text_.utf8_slice(begin, end);
  }

  // Returns the substring starting at `begin` in UTF-8.
  // `begin` is a code point index (not a UTF-8 byte index).
  absl::string_view slice(int begin) const {
    return this->text_.utf8_slice(begin);
  }

  int utf8_to_code_point_index(std::size_t utf8_index) const {
    return this->text_.utf8_to_code_point_index(utf8_index);
  }

  // Returns the character category at `index`.
  char character_category(int index) const {
    return text_analysis_.char_categories[index];
  }

  // Returns the beginning utf8 byte offset of `node`.
  // Note that `node->begin` stores Unicode code point position.
  std::size_t utf8_offset_begin(const NodeT& node) const {
    return this->text_.code_point_to_utf8_index(node.begin());
  }

  // Returns the beginning utf8 byte offset of `node`, excluding leading
  // whitespace. Note that `node->begin` stores Unicode code point position.
  std::size_t utf8_offset_begin_excluding_leading_whitespace(
      const NodeT& node) const {
    return this->text_.code_point_to_utf8_index(SkipWhitespaces(node.begin()));
  }

  // Returns the code point index of the node's surface begin.
  std::uint32_t node_surface_begin(const NodeT& node) {
    return this->text_.utf8_to_code_point_index(node.surface().data() -
                                                this->text_.str().data());
  }

  // Returns the end utf8 byte offset of `node`.
  // Note that `node->begin` stores Unicode code point position.
  std::size_t utf8_offset_end(const NodeT& node) const {
    return this->text_.code_point_to_utf8_index(node.end());
  }

  // Skip whitespaces and returns the valid index.
  int SkipWhitespaces(int pos) const {
    return text_analysis_.char_categories.SkipWhitespaces(pos);
  }

  // Skip whitespaces backward and returns the index of the first non-space code
  // point.
  int SkipWhitespacesBackward(int pos) const {
    return text_analysis_.char_categories.SkipWhitespacesBackward(pos);
  }

  // Returns the index of the last preceding space,
  // or pos if there are none.
  int FindLastPrecedingSpace(int pos) const {
    return text_analysis_.char_categories.FindLastPrecedingSpace(pos);
  }

  // Inserts a new node at the span of [begin, end).
  // The surface is set to the [surface_begin, end) slice.
  using BaseLatticeT::Insert;
  NodeT* Insert(int begin, int surface_begin, int end) {
    NodeT* node = BaseLatticeT::Insert(begin, surface_begin, end);

    // Keeps the longest node starting/ending at begin/end.
    if (!longest_begin_node_[begin] || longest_begin_node_[begin]->end() < end)
      longest_begin_node_[begin] = node;

    if (!longest_end_node_[end] || longest_end_node_[end]->begin() > begin)
      longest_end_node_[end] = node;

    return node;
  }
  NodeT* Insert(Span span) {
    return Insert(span.begin_ws, span.begin, span.end);
  }

  // Inserts a copy of the given node into the lattice and returns it.
  NodeT* CloneNode(NodeT* node) {
    auto* result = BaseLatticeT::CloneNode(node);
    result->attribute = node->attribute;
    result->tags_mask = node->tags_mask;
    result->semiotic_type = node->semiotic_type;
    result->subnodes = node->subnodes;
    return result;
  }

  // Returns true if there is at least one node at [begin, end).
  bool HasNode(int begin, int end) const {
    for (NodeT* node : this->begin_nodes(begin))
      if (node->end() == end) return true;
    return false;
  }

  // Returns a node if there is a semiotic node starting at the given position.
  NodeT* FindLongestSemioticNodeBeginAt(int begin) const {
    NodeT* result = nullptr;
    for (NodeT* node : this->begin_nodes(begin)) {
      if (node->has_semiotic_type() &&
          (result == nullptr || result->end() < node->end())) {
        result = node;
      }
    }
    return result;
  }

  // Whether the lattice has a semiotic node ending at the given position.
  bool HasSemioticNodeEndAt(int end) const {
    for (const NodeT* node : this->end_nodes(end))
      if (node->has_semiotic_type()) return true;
    return false;
  }

  std::string DebugString() const {
    std::string result;
    for (std::size_t i = 0, len = this->size(); i < len; ++i) {
      for (const NodeT* node : this->begin_nodes(i)) {
        absl::StrAppend(&result, node->DebugString());
        if (!this->is_fully_connected_left(node)) {
          absl::StrAppend(
              &result, " <- ",
              absl::StrJoin(this->prev_nodes(node), " | ",
                            [](std::string* out, const NodeT* node) {
                              node->DebugSurfaceAndPron(out);
                            }));
        }
        result += '\n';
      }
    }
    return result;
  }

  // Stores the boundary constraints, which are used
  // to annotate invalid nodes in the lattice.
  enum BoundaryConstraintType {
    BOUNDARY_ANY = 0,
    BOUNDARY_SPLIT = 1,
    BOUNDARY_JOIN = 2,
  };

  void SetBoundaryConstraint(int begin, BoundaryConstraintType type) {
    if (boundary_constraints_.empty()) {
      boundary_constraints_.resize(this->size() + 1, BOUNDARY_ANY);
      boundary_constraints_[0] = BOUNDARY_SPLIT;
      boundary_constraints_[this->size()] = BOUNDARY_SPLIT;
    }
    boundary_constraints_[begin] = type;
  }

  BoundaryConstraintType GetBoundaryConstraint(int begin) const {
    if (boundary_constraints_.empty())
      return (begin == 0 || begin == this->size()) ? BOUNDARY_SPLIT
                                                   : BOUNDARY_ANY;
    return static_cast<BoundaryConstraintType>(boundary_constraints_[begin]);
  }

  // Remove nodes that violate boundary constraints.
  void RemoveNodesWithInvalidBoundary() {
    if (boundary_constraints_.empty()) return;
    for (auto& node : this->each_begin_node()) {
      if (boundary_constraints_[node.begin()] == BOUNDARY_JOIN ||
          boundary_constraints_[node.end()] == BOUNDARY_JOIN) {
        node.add_attribute(NodeT::INVALID_NODE);
      }
      for (int n = node.begin() + 1; n < node.end(); ++n) {
        if (boundary_constraints_[n] == BOUNDARY_SPLIT) {
          node.add_attribute(NodeT::INVALID_NODE);
          break;
        }
      }
    }
  }

  // Calls shrink_to_fit over all vector members.
  void ShrinkToFit() {
    this->begin_nodes_.shrink_to_fit();
    this->end_nodes_.shrink_to_fit();
    longest_begin_node_.shrink_to_fit();
    longest_end_node_.shrink_to_fit();
    boundary_constraints_.shrink_to_fit();

    const int len = this->size();
    for (int index = 0; index <= len; ++index) {
      this->begin_nodes_[index].shrink_to_fit();
      this->end_nodes_[index].shrink_to_fit();
    }
  }

  bool is_debug() const { return debug_; }

  void ClearData() {
    BaseLatticeT::ClearData();
    longest_begin_node_.clear();
    longest_end_node_.clear();
    boundary_constraints_.clear();
    text_analysis_.Clear();
  }

  const JapaneseTextAnalysis& text_analysis() const { return text_analysis_; }

 protected:
  bool annotation_mismatch_allowed_ = false;
  bool annotation_inserted_allowed_ = true;
  SentencePathConstraint sentence_path_constraint_;

  void DeleteFromBegin(absl::Span<NodeT*> nodes) {
    BaseLatticeT::DeleteFromBegin(nodes);
    if (nodes.empty()) return;

    // Update longest_begin_node_
    const std::uint32_t index = nodes[0]->begin();
    absl::Span<NodeT* const> target = this->begin_nodes(index);
    const auto longest = absl::c_max_element(
        target,
        [](const NodeT* a, const NodeT* b) { return a->end() < b->end(); });
    longest_begin_node_[index] = longest != target.end() ? *longest : nullptr;
  }

  void DeleteFromEnd(absl::Span<NodeT*> nodes) {
    BaseLatticeT::DeleteFromEnd(nodes);
    if (nodes.empty()) return;

    // Update longest_end_node_
    const std::uint32_t index = nodes[0]->end();
    absl::Span<NodeT* const> target = this->end_nodes(index);
    const auto longest = absl::c_max_element(
        target,
        [](const NodeT* a, const NodeT* b) { return a->begin() < b->begin(); });
    longest_end_node_[index] = longest != target.end() ? *longest : nullptr;
  }

 private:
  template <typename, std::derived_from<subako_nlp::TextLatticeNode> T,
            typename, std::derived_from<subako_nlp::ReadOnlyTextLattice<T>>>
  friend class ::subako_nlp::TextLattice;

  bool debug_ = false;
  std::vector<NodeT*> longest_begin_node_;
  std::vector<NodeT*> longest_end_node_;
  std::vector<std::uint8_t> boundary_constraints_;
  JapaneseTextAnalysis text_analysis_;
};

}  // namespace mecari

#endif  // MECARI_BASE_JAPANESE_LATTICE_H_
