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

#ifndef MECARI_TESTING_LATTICE_H_
#define MECARI_TESTING_LATTICE_H_

#include <vector>

namespace mecari {

// Returns nodes exactly at the span of [begin, end).
template <typename LatticeT>
std::vector<typename LatticeT::value_type*> GetNodes(const LatticeT& lattice,
                                                     int begin, int end) {
  std::vector<typename LatticeT::value_type*> results;
  for (auto* node : lattice.begin_nodes(begin))
    if (node->end() == end) results.push_back(node);
  return results;
}

}  // namespace mecari

#endif  // MECARI_TESTING_LATTICE_H_
