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

#ifndef MECARI_SUBNODES_ITERATOR_H_
#define MECARI_SUBNODES_ITERATOR_H_

#include <cstddef>
#include <iostream>
#include <iterator>
#include <ostream>
#include <type_traits>

#include "absl/log/check.h"
#include "absl/types/span.h"

namespace mecari {

// Advances node_index and subnode_index to point to the next subnode.
template <typename NodePtrT>
inline void NextSubNode(absl::Span<NodePtrT> nodes, std::size_t* node_index,
                        std::size_t* subnode_index) {
  DCHECK_LT(*node_index, nodes.size());
  DCHECK_LT(*subnode_index, nodes[*node_index]->subnodes.size());
  if (*subnode_index + 1 != nodes[*node_index]->subnodes.size() ||
      *node_index + 1 == nodes.size()) {
    ++(*subnode_index);
  } else {
    ++(*node_index);
    *subnode_index = 0;
  }
}

// Advances node_index and subnode_index to point to the previous subnode.
// Subnode must not be the first one.
template <typename NodePtrT>
inline void PrevSubNode(absl::Span<NodePtrT> nodes, std::size_t* node_index,
                        std::size_t* subnode_index) {
  DCHECK(!(*node_index == 0 && *subnode_index == 0));
  if (*subnode_index != 0) {
    --(*subnode_index);
  } else {
    --(*node_index);
    *subnode_index = nodes[*node_index]->subnodes.size() - 1;
  }
}

// Returns the index of the last subnode of the last node + 1.
// Returns 0 if the nodes are empty.
template <typename NodePtrT>
inline std::size_t GetSubNodeEnd(absl::Span<NodePtrT> nodes) {
  return nodes.empty() ? 0 : nodes.back()->subnodes.size();
}

template <typename NodePtrType>
struct SubNodeSpan {
  SubNodeSpan(absl::Span<NodePtrType> nodes, std::size_t subnode_begin,
              std::size_t subnode_end)
      : nodes(nodes), subnode_begin(subnode_begin), subnode_end(subnode_end) {
    // Normalize representation of the end subnode.
    if (!nodes.empty() && subnode_end == 0) {
      this->nodes.remove_suffix(1);
      this->subnode_end = GetSubNodeEnd(this->nodes);
    }
  }
  explicit SubNodeSpan(absl::Span<NodePtrType> nodes)
      : SubNodeSpan(nodes, 0, GetSubNodeEnd(nodes)) {}
  SubNodeSpan() : SubNodeSpan({}, 0, 0) {}
  SubNodeSpan(const SubNodeSpan&) = default;

  absl::Span<NodePtrType> nodes;
  std::size_t subnode_begin;
  std::size_t subnode_end;
};

// Iterator over SubNodes of a Node span.
template <typename NodePtrType>
class SubNodesIterator {
  using NodeT = typename std::remove_pointer_t<NodePtrType>;
  using SubNodeT = typename NodeT::value_type;

 public:
  using iterator_category = std::bidirectional_iterator_tag;
  using value_type =
      std::conditional_t<std::is_const_v<NodeT>, const SubNodeT, SubNodeT>;
  using reference = std::add_lvalue_reference_t<value_type>;
  using pointer = std::add_pointer_t<value_type>;
  using difference_type = std::ptrdiff_t;

  SubNodesIterator() : node_index_(0), subnode_index_(0) {}

  SubNodesIterator(SubNodeSpan<NodePtrType> span, std::size_t node_index,
                   std::size_t subnode_index)
      : span_(span), node_index_(node_index), subnode_index_(subnode_index) {
    DCHECK_LE(node_index, span.nodes.size());
    DCHECK(node_index != 0 || subnode_index >= span.subnode_begin);
#ifndef NDEBUG
    if (node_index == span.nodes.size() - 1)
      DCHECK_LE(subnode_index, span.subnode_end);
#endif
  }

  SubNodesIterator(const SubNodesIterator<NodePtrType>&) = default;
  SubNodesIterator& operator=(const SubNodesIterator<NodePtrType>&) = default;

  static SubNodesIterator<NodePtrType> begin(SubNodeSpan<NodePtrType> span) {
    return {span, 0, span.subnode_begin};
  }

  static SubNodesIterator<NodePtrType> end(SubNodeSpan<NodePtrType> span) {
    std::size_t node_index, subnode_index;
    if (span.nodes.empty()) {
      node_index = 0;
      subnode_index = 0;
    } else {
      node_index = span.nodes.size() - 1;
      subnode_index = span.subnode_end;
    }
    return {span, node_index, subnode_index};
  }

  reference operator*() const {
    DCHECK(!at_end());
    return span_.nodes[node_index_]->subnodes[subnode_index_];
  }

  pointer operator->() const {
    DCHECK(!at_end());
    return &span_.nodes[node_index_]->subnodes[subnode_index_];
  }

  SubNodesIterator<NodePtrType>& operator++() {
    DCHECK(!at_end());
    NextSubNode(span_.nodes, &node_index_, &subnode_index_);
    return *this;
  }

  SubNodesIterator<NodePtrType> operator++(int) {
    auto copy = *this;
    ++(*this);
    return copy;
  }

  SubNodesIterator<NodePtrType>& operator--() {
    DCHECK(!at_begin());
    PrevSubNode(span_.nodes, &node_index_, &subnode_index_);
    return *this;
  }

  SubNodesIterator<NodePtrType> operator--(int) {
    auto copy = *this;
    --(*this);
    return copy;
  }

  bool operator==(const SubNodesIterator<NodePtrType>& rhs) const {
    DCHECK_EQ(span_.nodes.data(), rhs.span_.nodes.data());
    return node_index_ == rhs.node_index_ &&
           subnode_index_ == rhs.subnode_index_;
  }

  bool operator!=(const SubNodesIterator<NodePtrType>& rhs) const {
    return !(*this == rhs);
  }

  const NodeT& node() const { return *span_.nodes[node_index_]; }
  std::size_t node_index() const { return node_index_; }
  std::size_t subnode_index() const { return subnode_index_; }
  SubNodeSpan<NodePtrType> span() { return span_; }
  absl::Span<NodePtrType> node_span() { return span_.nodes; }

  bool at_begin() const {
    return node_index_ == 0 && subnode_index_ == span_.subnode_begin;
  }

 private:
  bool at_end() const {
    return node_index_ == span_.nodes.size() ||
           (node_index_ == span_.nodes.size() - 1 &&
            span_.subnode_end == subnode_index_);
  }

  SubNodeSpan<NodePtrType> span_;
  std::size_t node_index_;
  std::size_t subnode_index_;
};

template <typename NodePtrType>
std::ostream& operator<<(std::ostream& out,
                         const SubNodesIterator<NodePtrType>& it) {
  return out << "SubNodesIterator { " << it.node_index() << ", "
             << it.subnode_index() << " }";
}

template <typename NodePtrType>
class ReverseSubNodesIterator
    : public std::reverse_iterator<SubNodesIterator<NodePtrType>> {
  using Base = std::reverse_iterator<SubNodesIterator<NodePtrType>>;
  using NodeT = typename std::remove_pointer_t<NodePtrType>;
  using SubNodeT = typename NodeT::value_type;

 public:
  using typename Base::difference_type;
  using typename Base::iterator_category;
  using typename Base::pointer;
  using typename Base::reference;
  using typename Base::value_type;

  using Base::Base;

  // Shadow the `std::reverse_iterator` increment and decrement operators, which
  // return `Base&` / `Base`. Returning the derived type is required to satisfy
  // `std::input_or_output_iterator`.
  ReverseSubNodesIterator& operator++() {
    Base::operator++();
    return *this;
  }
  ReverseSubNodesIterator operator++(int) {
    auto copy = *this;
    Base::operator++();
    return copy;
  }
  ReverseSubNodesIterator& operator--() {
    Base::operator--();
    return *this;
  }
  ReverseSubNodesIterator operator--(int) {
    auto copy = *this;
    Base::operator--();
    return copy;
  }

  const NodeT& node() const { return this->current.node(); }
  std::size_t node_index() const { return this->current.node_index(); }
  std::size_t subnode_index() const { return this->current.subnode_index(); }
  SubNodeSpan<NodePtrType> span() { return this->current.span(); }
  absl::Span<NodePtrType> node_span() { return this->current.node_span(); }
};

template <typename NodePtrType>
std::ostream& operator<<(std::ostream& out,
                         const ReverseSubNodesIterator<NodePtrType>& it) {
  return out << "ReverseSubNodesIterator { " << it.node_index() << ", "
             << it.subnode_index() << " }";
}

template <typename NodePtrType>
class SubNodesRange {
 public:
  using iter = SubNodesIterator<NodePtrType>;
  using const_iter = SubNodesIterator<const NodePtrType>;

  explicit SubNodesRange(SubNodeSpan<NodePtrType> span) : span_(span) {}

  iter begin() const { return iter::begin(span_); }
  iter end() const { return iter::end(span_); }

  const_iter cbegin() const { return const_iter::begin(span_); }
  const_iter cend() const { return const_iter::end(span_); }

  ReverseSubNodesIterator<NodePtrType> rbegin() const {
    return ReverseSubNodesIterator<NodePtrType>(end());
  }
  ReverseSubNodesIterator<NodePtrType> rend() const {
    return ReverseSubNodesIterator<NodePtrType>(begin());
  }

  ReverseSubNodesIterator<const NodePtrType> crbegin() const {
    return ReverseSubNodesIterator<const NodePtrType>(cend());
  }
  ReverseSubNodesIterator<const NodePtrType> crend() const {
    return ReverseSubNodesIterator<const NodePtrType>(begin());
  }

 private:
  SubNodeSpan<NodePtrType> span_;
};

template <typename NodePtrType>
class ReverseSubNodesRange {
 public:
  using iter = ReverseSubNodesIterator<NodePtrType>;
  using const_iter = ReverseSubNodesIterator<const NodePtrType>;

  explicit ReverseSubNodesRange(SubNodeSpan<NodePtrType> span) : span_(span) {}

  iter begin() const { return iter(SubNodesIterator<NodePtrType>::end(span_)); }
  iter end() const { return iter(SubNodesIterator<NodePtrType>::begin(span_)); }

  const_iter cbegin() const {
    return const_iter(SubNodesIterator<const NodePtrType>::end(span_));
  }
  const_iter cend() const {
    return const_iter(SubNodesIterator<const NodePtrType>::begin(span_));
  }

  SubNodesIterator<NodePtrType> rbegin() const {
    return SubNodesIterator<NodePtrType>::begin(span_);
  }

  SubNodesIterator<NodePtrType> rend() const {
    return SubNodesIterator<NodePtrType>::end(span_);
  }

  SubNodesIterator<const NodePtrType> crbegin() const {
    return SubNodesIterator<const NodePtrType>::begin();
  }
  SubNodesIterator<const NodePtrType> crend() const {
    return SubNodesIterator<const NodePtrType>::end();
  }

 private:
  SubNodeSpan<NodePtrType> span_;
};

template <typename NodePtrType>
SubNodesRange<NodePtrType> MakeSubNodesRange(SubNodeSpan<NodePtrType> span) {
  return SubNodesRange<NodePtrType>(span);
}

template <typename NodePtrType>
SubNodesRange<NodePtrType> MakeSubNodesRange(absl::Span<NodePtrType> nodes) {
  return SubNodesRange<NodePtrType>(SubNodeSpan<NodePtrType>(nodes));
}

template <typename NodePtrType>
SubNodesRange<NodePtrType> MakeSubNodesRange(absl::Span<NodePtrType> nodes,
                                             std::size_t subnode_begin,
                                             std::size_t subnode_end) {
  return SubNodesRange<NodePtrType>(
      SubNodeSpan<NodePtrType>(nodes, subnode_begin, subnode_end));
}

template <typename NodePtrType>
SubNodesRange<NodePtrType> MakeSubNodesRange(
    SubNodesIterator<NodePtrType> begin, SubNodesIterator<NodePtrType> end) {
  DCHECK_EQ(begin.span().nodes.data(), end.span().nodes.data());
  return SubNodesRange<NodePtrType>(SubNodeSpan<NodePtrType>(
      begin.node_span().subspan(begin.node_index(),
                                end.node_index() - begin.node_index() + 1),
      begin.subnode_index(), end.subnode_index()));
}

template <typename NodePtrType>
SubNodesRange<NodePtrType> MakeSubNodesRange(absl::Span<NodePtrType> nodes,
                                             std::size_t subnode_begin) {
  return MakeSubNodesRange(nodes, subnode_begin, GetSubNodeEnd(nodes));
}

template <typename NodePtrType>
ReverseSubNodesRange<NodePtrType> MakeReverseSubNodesRange(
    SubNodeSpan<NodePtrType> span) {
  return ReverseSubNodesRange<NodePtrType>(span);
}

template <typename NodePtrType>
ReverseSubNodesRange<NodePtrType> MakeReverseSubNodesRange(
    absl::Span<NodePtrType> nodes) {
  return ReverseSubNodesRange<NodePtrType>(SubNodeSpan<NodePtrType>(nodes));
}

template <typename NodePtrType>
ReverseSubNodesRange<NodePtrType> MakeReverseSubNodesRange(
    absl::Span<NodePtrType> nodes, std::size_t subnode_begin,
    std::size_t subnode_end) {
  return ReverseSubNodesRange<NodePtrType>(
      SubNodeSpan<NodePtrType>(nodes, subnode_begin, subnode_end));
}

}  // namespace mecari

#endif  // MECARI_SUBNODES_ITERATOR_H_
