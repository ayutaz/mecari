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

#include "mecari/semiotic/japanese_populate_fractions.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/base_japanese_lattice.h"
#include "mecari/base_japanese_node.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_numeric_spans.h"
#include "mecari/semiotic/japanese_semiotic_populator.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using Node = BaseJapaneseNode<BaseJapaneseSubNode>;
using Allocator = BaseJapaneseLatticeAllocator<Node>;
class Lattice : public BaseJapaneseLattice<Lattice, Node, Allocator> {};

void PopulateFractions(Lattice* lattice,
                       PronType pron_type = PronType::kProns) {
  SemioticLatticePopulator<Lattice> semiotic_populator(lattice, pron_type);
  PopulateFractions(FindNumericSpans(lattice->text()), &semiotic_populator);
  semiotic_populator.Finish();
}

TEST(JapanesePopulateFractionsTest, BasicTest) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("3/4"));
  PopulateFractions(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "3/4 よん_1 ぶん_0 の_0 さん_0 0 3 UNK FRACTION\n");
}

}  // namespace
}  // namespace mecari
