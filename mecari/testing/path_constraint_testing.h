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

#ifndef MECARI_TESTING_PATH_CONSTRAINT_TESTING_H_
#define MECARI_TESTING_PATH_CONSTRAINT_TESTING_H_

#include <vector>

#include "absl/container/inlined_vector.h"
#include "absl/types/span.h"
#include "mecari/path_constraint.h"
#include "subako_nlp/text_lattice/viterbi_decoder.h"

namespace mecari {

// Simulates right-to-left A* search on a given path to verify if it matches
// the SentencePathConstraint. Used in unit tests and benchmarks.
template <typename NodeT>
bool MatchesPathConstraint(absl::Span<const NodeT* const> path,
                           const SentencePathConstraint& constraint) {
  using StateT = PathConstraintSearchState<NodeT>;
  using Link = ::subako_nlp::TextLatticeViterbiPathLink<const NodeT, StateT>;
  StateT state{constraint.tokens_info().size(), 0};
  PathConstraintTransition<NodeT> transition{constraint};

  absl::InlinedVector<Link, 16> chain;
  chain.reserve(path.size() + 1);
  chain.push_back({nullptr, nullptr, state});
  Link* top = &chain.back();

  for (auto it = path.rbegin(); it != path.rend(); ++it) {
    auto next_state = transition(
        *it,
        ::subako_nlp::TextLatticeViterbiPathToEnd<const NodeT, StateT>(top));
    if (!next_state.has_value()) {
      return false;
    }
    state = *next_state;
    chain.push_back({*it, top, state});
    top = &chain.back();
  }
  return IsPathConstraintSatisfied(state);
}

}  // namespace mecari

#endif  // MECARI_TESTING_PATH_CONSTRAINT_TESTING_H_
