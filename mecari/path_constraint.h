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

#ifndef MECARI_PATH_CONSTRAINT_H_
#define MECARI_PATH_CONSTRAINT_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/inlined_vector.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "mecari/corpus.pb.h"
#include "mecari/fuzzy_pron/japanese_fuzzy_pron_match.h"
#include "mecari/span.h"
#include "mecari/special_prons.h"
#include "subako_nlp/text_lattice/viterbi_decoder.h"

namespace mecari {

// Returns true if the token has a constraint.
// If the token does not have a constraint, it can processed
// directly as plain text.
bool TokenHasConstraint(const Token& token);

// Returns true if the sentence has a constraint.
// If the sentence does not have a constraint, it can processed
// directly as plain text.
bool SentenceHasConstraint(const AnnotatedSentence& annotation);

// Returns true if `pron` is a special constraint part that is NOT treated as a
// literal pronunciation to match: empty (kEmptyPron), unknown/wildcard
// (kUnkPron), or a generic any-sil (IsAnySilPrefix). Specific silences like
// "sil-m" are NOT special — they fall through to exact/fuzzy pron matching.
//
// This intentionally mirrors the subnode predicate used in
// PathConstraintIsSpecialNode for consistency.
inline bool IsConstraintSpecialPart(absl::string_view pron) {
  return pron == ::mecari::kEmptyPron || pron == ::mecari::kUnkPron ||
         ::mecari::IsAnySilPrefix(pron);
}

// Returns true if `node` is a trailing-swallowable special node: all its
// subnodes are empty (kEmptyPron), unknown (kUnkPron), or generic any-sil
// (IsAnySilPrefix). Specific silences like "sil-m" are NOT swallowable.
template <typename NodeT>
inline bool PathConstraintIsSpecialNode(const NodeT* node) {
  return absl::c_all_of(node->subnodes, [](const auto& subnode) {
    return IsConstraintSpecialPart(subnode.pron());
  });
}

// Precomputed sentence constraints.
class SentencePathConstraint {
 public:
  struct TokenInfo {
    // Whether this token contains pronunciation parts that require
    // the full `MatchPathConstraint` processing (due to "*" or "sil").
    bool has_wildcard = false;

    bool is_literal_or_passthrough = false;
    bool has_pron_constraint = false;
    std::string constraint_pron;
    const Token* token = nullptr;
    Span span;
  };

  SentencePathConstraint() = default;
  SentencePathConstraint(const AnnotatedSentence& annotation,
                         absl::Span<const Span> spans) {
    tokens_info_.reserve(annotation.tokens_size());
    for (std::size_t i = 0; i < annotation.tokens_size(); ++i) {
      const Token& token = annotation.tokens(i);
      TokenInfo& info = tokens_info_.emplace_back();
      info.token = &token;
      info.span = spans[i];
      info.is_literal_or_passthrough =
          (token.token_type() == Token::LITERAL ||
           token.token_type() == Token::PASSTHROUGH);
      info.has_pron_constraint = TokenHasConstraint(token);

      for (const auto& part : token.pron_parts()) {
        if (part.pron() == ::mecari::kUnkPron ||
            part.pron() == ::mecari::kAnySil) {
          info.has_wildcard = true;
        }
        // Special prons ("∅", "*", "sil") are matched via special logic
        // in `MatchPathConstraint` rather than via the `constraint_pron`
        // string.
        if (!IsConstraintSpecialPart(part.pron())) {
          absl::StrAppend(&info.constraint_pron, part.pron());
        }
      }
    }
  }

  const std::vector<TokenInfo>& tokens_info() const { return tokens_info_; }
  bool empty() const { return tokens_info_.empty(); }

 private:
  std::vector<TokenInfo> tokens_info_;
};

// Forward cursor over the subnodes of a sequence of lattice nodes spanning a
// single token. The sequence starts with `lnode` followed by nodes along
// `path_to_end` up to `total_nodes`.
template <typename NodeT, typename PathT>
class PathConstraintSubnodeCursor {
 public:
  using PathIterator = decltype(std::declval<const PathT&>().begin());

  PathConstraintSubnodeCursor(const NodeT* lnode, const PathT& path_to_end,
                              std::size_t total_nodes)
      : current_node_(lnode),
        path_it_(path_to_end.begin()),
        remaining_path_nodes_(total_nodes > 1 ? total_nodes - 1 : 0),
        sub_idx_(0),
        subnode_index_(0) {
    if (total_nodes == 0 || current_node_ == nullptr ||
        current_node_->subnodes.empty()) {
      AdvanceNode();
    }
  }

  bool at_end() const { return current_node_ == nullptr; }

  const auto& subnode() const { return current_node_->subnodes[sub_idx_]; }

  std::size_t subnode_index() const { return subnode_index_; }

  void Next() {
    if (at_end()) return;
    ++subnode_index_;
    ++sub_idx_;
    if (sub_idx_ >= current_node_->subnodes.size()) {
      AdvanceNode();
    }
  }

 private:
  void AdvanceNode() {
    while (remaining_path_nodes_ > 0) {
      current_node_ = (*path_it_).node;
      ++path_it_;
      --remaining_path_nodes_;
      sub_idx_ = 0;
      if (!current_node_->subnodes.empty()) {
        return;
      }
    }
    current_node_ = nullptr;
    sub_idx_ = 0;
  }

  const NodeT* current_node_ = nullptr;
  PathIterator path_it_;
  std::size_t remaining_path_nodes_ = 0;
  std::size_t sub_idx_ = 0;
  std::size_t subnode_index_ = 0;
};

template <typename NodeT, typename PathT>
PathConstraintSubnodeCursor(const NodeT*, const PathT&, std::size_t)
    -> PathConstraintSubnodeCursor<NodeT, PathT>;

// Recursively matches subnode sequence against constraint parts using
// memoization.
template <typename CursorT>
inline bool MatchPathConstraint(
    CursorT cursor,
    const google::protobuf::RepeatedPtrField<Token::PronPart>& parts,
    std::size_t part_idx, std::size_t stride,
    absl::Span<const std::size_t> subnode_byte_offsets,
    absl::string_view path_token_pron, absl::Span<int8_t> memo) {
  if (cursor.at_end() && part_idx == parts.size()) {
    return true;
  }

  const std::size_t state_idx = cursor.subnode_index() * stride + part_idx;

  if (state_idx < memo.size() && memo[state_idx] != -1) {
    return memo[state_idx] == 1;
  }

  auto memoize = [&](bool outcome) {
    if (state_idx < memo.size()) {
      memo[state_idx] = outcome ? 1 : 0;
    }
    return outcome;
  };

  // Empty (kEmptyPron) and unknown (kUnkPron) subnodes can be skipped
  // implicitly (consuming 1 subnode, 0 parts). Specific silences like "sil-m"
  // are not skipped here; they are only matchable by an explicit sil part.
  if (!cursor.at_end()) {
    const auto& subnode = cursor.subnode();
    if (subnode.pron() == ::mecari::kEmptyPron ||
        subnode.pron() == ::mecari::kUnkPron) {
      auto next_cursor = cursor;
      next_cursor.Next();
      if (MatchPathConstraint(next_cursor, parts, part_idx, stride,
                              subnode_byte_offsets, path_token_pron, memo)) {
        return memoize(true);
      }
    }
  }

  if (part_idx == parts.size()) {
    return memoize(false);
  }

  const Token::PronPart& part = parts[part_idx];
  if (IsConstraintSpecialPart(part.pron())) {
    if (part.pron() == ::mecari::kUnkPron) {
      // "*" matches 1 or more subnodes
      auto next_cursor = cursor;
      while (!next_cursor.at_end()) {
        next_cursor.Next();
        if (MatchPathConstraint(next_cursor, parts, part_idx + 1, stride,
                                subnode_byte_offsets, path_token_pron, memo)) {
          return memoize(true);
        }
      }
      return memoize(false);
    } else if (part.pron() == ::mecari::kEmptyPron) {
      // "∅" matches 0 subnodes
      if (MatchPathConstraint(cursor, parts, part_idx + 1, stride,
                              subnode_byte_offsets, path_token_pron, memo)) {
        return memoize(true);
      }
      if (!cursor.at_end()) {
        const auto& subnode = cursor.subnode();
        if (subnode.pron() == ::mecari::kEmptyPron) {
          auto next_cursor = cursor;
          next_cursor.Next();
          if (MatchPathConstraint(next_cursor, parts, part_idx + 1, stride,
                                  subnode_byte_offsets, path_token_pron,
                                  memo)) {
            return memoize(true);
          }
        }
      }
      return memoize(false);
    } else {  // "sil"
      // Silence matches 1 or more silence subnodes
      auto next_cursor = cursor;
      while (!next_cursor.at_end()) {
        const auto& subnode = next_cursor.subnode();
        if (!absl::StartsWith(subnode.pron(), ::mecari::kAnySil)) {
          break;
        }
        next_cursor.Next();
        if (MatchPathConstraint(next_cursor, parts, part_idx + 1, stride,
                                subnode_byte_offsets, path_token_pron, memo)) {
          return memoize(true);
        }
      }
      return memoize(false);
    }
  }

  if (cursor.at_end()) return memoize(false);

  // 1-to-1 and many subnodes to 1 part match using FuzzyPronStartsWith
  const auto& subnode = cursor.subnode();
  absl::string_view remaining_path_view =
      path_token_pron.substr(subnode_byte_offsets[cursor.subnode_index()]);
  int consumed = 0;
  int score = ::mecari::FuzzyPronStartsWith(remaining_path_view, part.pron(),
                                            &consumed, nullptr);
  if (score > 0 && consumed > 0) {
    const std::size_t start_offset =
        subnode_byte_offsets[cursor.subnode_index()];
    const std::size_t target_offset = start_offset + consumed;
    auto after_cursor = cursor;
    while (!after_cursor.at_end() &&
           subnode_byte_offsets[after_cursor.subnode_index()] < target_offset) {
      after_cursor.Next();
    }
    if (subnode_byte_offsets[after_cursor.subnode_index()] == target_offset) {
      if (MatchPathConstraint(after_cursor, parts, part_idx + 1, stride,
                              subnode_byte_offsets, path_token_pron, memo)) {
        return memoize(true);
      }
    }
  }

  // 1 subnode to many parts match
  std::string merged_parts = part.pron();
  for (std::size_t count = 2; part_idx + count <= parts.size(); ++count) {
    const auto& next_part = parts[part_idx + count - 1];
    if (::mecari::IsSpecialPron(next_part.pron())) break;
    absl::StrAppend(&merged_parts, next_part.pron());
    if (::mecari::FuzzyPronEq(subnode.pron(), merged_parts)) {
      auto next_cursor = cursor;
      next_cursor.Next();
      if (MatchPathConstraint(next_cursor, parts, part_idx + count, stride,
                              subnode_byte_offsets, path_token_pron, memo)) {
        return memoize(true);
      }
    }
  }

  return memoize(false);
}

// Constraint state for use with DecodeWithConstrainedSearch.
//
// The A* search expands nodes right-to-left (from EOS toward BOS). This state
// tracks which token we are currently matching and how many nodes have been
// accumulated for it so far.
template <typename NodeT = void>
struct PathConstraintSearchState {
  // Index of the token currently being matched (counts down from
  // tokens.size() toward 0 as we move left).
  std::size_t token_idx = 0;
  // Number of nodes accumulated for the current in-progress token.
  std::size_t token_node_count = 0;
  // Whether this state is Markovian and can be safely deduplicated in the
  // closed set of constrained search.
  bool closed_set_eligible = true;

  bool is_closed_set_eligible() const { return closed_set_eligible; }

  friend bool operator==(const PathConstraintSearchState& a,
                         const PathConstraintSearchState& b) {
    return a.token_idx == b.token_idx &&
           a.token_node_count == b.token_node_count &&
           a.closed_set_eligible == b.closed_set_eligible;
  }

  template <typename H>
  friend H AbslHashValue(H h, const PathConstraintSearchState& s) {
    return H::combine(std::move(h), s.token_idx, s.token_node_count,
                      s.closed_set_eligible);
  }
};

// Returns the constraint transition function and terminal predicate for use
// with DecodeWithConstrainedSearch, given a precomputed SentencePathConstraint.
//
// The transition function returns std::nullopt to prune a hypothesis, or an
// updated state if the node is compatible. The terminal predicate returns
// true when all tokens have been successfully matched.
//
//
// This is needed because not all annotation constraints can be guaranteed
// by simply marking mismatching nodes as invalid. Consider the following:
//
// Input:
// - text: 東野宮
// - pron constraint: ひがしののみや
//
// Lexicon:
// - 東 ひがし
// - 東 ひがしの
// - 野宮 ののみや
// - 野宮 のみや
//
// Here, all the nodes in the lattice will be allowed.
// This can result in an incorrect path such as 1 → 4, producing ひがしのみや.
// Similarly, if the pron constraint is ひがしのみや, constraining only the
// nodes could still result in ひがしののみや.
template <typename NodeT>
struct PathConstraintTransition {
  const SentencePathConstraint& constraint;

  template <typename PathT>
  std::optional<PathConstraintSearchState<NodeT>> operator()(
      const NodeT* lnode, const PathT& path_to_end) const {
    auto state = (*path_to_end.begin()).state;
    if (state.token_idx == 0) {
      // No more tokens to match; only BOS (ending at 0) is allowed.
      if (lnode->end() == 0) {
        return state;
      }
      return std::nullopt;
    }

    const auto& tokens = constraint.tokens_info();
    const auto& info = tokens[state.token_idx - 1];
    const Span& span = info.span;
    const int expected_begin =
        info.token->has_preceding_space() ? span.begin_ws : span.begin;

    // If the node starts at or after the token's right boundary (span.end),
    // it can only be swallowed if this is the last token (state.token_idx == 1)
    // and it is a valid swallowable special node.
    if (lnode->begin() >= span.end) {
      if (state.token_idx == 1 && PathConstraintIsSpecialNode(lnode)) {
        ++state.token_node_count;
        return state;
      }
      return std::nullopt;
    }

    if (info.is_literal_or_passthrough) {
      if (state.token_node_count == 0) {
        const bool last_token = (state.token_idx == 1);
        if (lnode->end() != span.end &&
            !(last_token && lnode->end() >= span.end &&
              PathConstraintIsSpecialNode(lnode))) {
          return std::nullopt;
        }
      }

      if (lnode->begin() > expected_begin) {
        // Intermediate node inside this literal token. Keep token_node_count
        // clamped so that all paths arriving at the same lattice node share
        // the same Markov search state and can be pruned by the closed set.
        state.token_node_count = 1;
        return state;
      }

      if (lnode->begin() < expected_begin) {
        return std::nullopt;
      }

      // lnode->begin() == expected_begin: literal token matched.
      --state.token_idx;
      state.token_node_count = 0;
      return state;
    }

    // Consume nodes right-to-left, checking at each token's left boundary.
    ++state.token_node_count;

    if (lnode->begin() > expected_begin) {
      // We're still inside this token's span; accumulate and continue.
      // If this token has pronunciation constraints, the partial pronunciation
      // is stored in `path_to_end` rather than in `state`. Because different
      // paths may arrive at the same node with different partial
      // pronunciations, intermediate states within pron-constrained tokens
      // are non-Markovian and must NOT be deduplicated in the closed set.
      if (info.has_pron_constraint) {
        state.closed_set_eligible = false;
      }
      return state;
    }

    if (lnode->begin() < expected_begin) {
      // Overshot the token's left boundary; incompatible segmentation.
      return std::nullopt;
    }

    // lnode->begin() == expected_begin: we've reached this token's left edge.
    // Find the rightmost node of this token (the last node in left-to-right
    // order).
    const NodeT* rightmost = lnode;
    if (state.token_node_count > 1) {
      std::size_t remaining = state.token_node_count - 1;
      for (const auto& step : path_to_end) {
        --remaining;
        if (remaining == 0) {
          rightmost = step.node;
          break;
        }
      }
      if (remaining > 0) {
        return std::nullopt;
      }
    }

    // Check that the rightmost node ends exactly at the token's right boundary,
    // modulo swallowable trailing special nodes.
    const bool last_token = (state.token_idx == 1);
    if (rightmost->end() != span.end &&
        !(last_token && rightmost->end() >= span.end &&
          PathConstraintIsSpecialNode(rightmost))) {
      return std::nullopt;
    }

    // Check pronunciation compatibility.
    if (info.has_pron_constraint && !info.is_literal_or_passthrough) {
      // Compute the concatenated path pronunciation for this token's nodes.
      std::string path_token_pron;
      std::size_t subnodes_count = lnode->subnodes.size();
      absl::InlinedVector<std::size_t, 8> subnode_byte_offsets;
      if (info.has_wildcard) {
        subnode_byte_offsets.reserve(subnodes_count + 1);
      }
      for (const auto& subnode : lnode->subnodes) {
        if (info.has_wildcard) {
          subnode_byte_offsets.push_back(path_token_pron.size());
        }
        if (!IsConstraintSpecialPart(subnode.pron())) {
          absl::StrAppend(&path_token_pron, subnode.pron());
        }
      }
      if (state.token_node_count > 1) {
        std::size_t remaining = state.token_node_count - 1;
        for (const auto& step : path_to_end) {
          subnodes_count += step.node->subnodes.size();
          for (const auto& subnode : step.node->subnodes) {
            if (info.has_wildcard) {
              subnode_byte_offsets.push_back(path_token_pron.size());
            }
            if (!IsConstraintSpecialPart(subnode.pron())) {
              absl::StrAppend(&path_token_pron, subnode.pron());
            }
          }
          if (--remaining == 0) break;
        }
      }
      if (info.has_wildcard) {
        subnode_byte_offsets.push_back(path_token_pron.size());
      }

      if (!info.has_wildcard) {
        if (!info.constraint_pron.empty() &&
            !::mecari::FuzzyPronEq(path_token_pron, info.constraint_pron)) {
          return std::nullopt;
        }
      } else {
        // Wildcard path: use full recursive matching.
        const std::size_t stride = info.token->pron_parts_size() + 1;
        absl::InlinedVector<int8_t, 32> memo((subnodes_count + 1) * stride, -1);
        PathConstraintSubnodeCursor cursor(lnode, path_to_end,
                                           state.token_node_count);
        if (!MatchPathConstraint(cursor, info.token->pron_parts(), 0, stride,
                                 subnode_byte_offsets, path_token_pron,
                                 absl::MakeSpan(memo))) {
          return std::nullopt;
        }
      }
    }

    // Token matched: move to the next token to the left.
    --state.token_idx;
    state.token_node_count = 0;
    state.closed_set_eligible = true;
    return state;
  }
};

template <typename NodeT>
bool IsPathConstraintSatisfied(const PathConstraintSearchState<NodeT>& state) {
  return state.token_idx == 0 && state.token_node_count == 0;
}

// Performs constrained A* search, encapsulating state, transition, and terminal
// predicate setup. Used across Japanese analyzers.
template <typename LatticeT, typename ScorerRef>
std::vector<typename LatticeT::value_type*> DecodeWithPathConstraintSearch(
    const LatticeT& lattice, ScorerRef scorer) {
  using NodeT = typename LatticeT::value_type;
  const auto& constraint = lattice.sentence_path_constraint();
  PathConstraintSearchState<NodeT> initial_state{
      constraint.tokens_info().size(), 0};
  return ::subako_nlp::TextLatticeViterbiDecoder<
      LatticeT>::DecodeWithConstrainedSearch(lattice, scorer, initial_state,
                                             PathConstraintTransition<NodeT>{
                                                 constraint},
                                             IsPathConstraintSatisfied<NodeT>);
}

}  // namespace mecari

#endif  // MECARI_PATH_CONSTRAINT_H_
