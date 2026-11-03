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

#include "mecari/semiotic/japanese_populate_base_prefixed_digits.h"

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

using ::testing::IsEmpty;

using Node = BaseJapaneseNode<BaseJapaneseSubNode>;
using Allocator = BaseJapaneseLatticeAllocator<Node>;
class Lattice : public BaseJapaneseLattice<Lattice, Node, Allocator> {};

void PopulateBasePrefixedDigits(Lattice* lattice,
                                PronType pron_type = PronType::kProns) {
  SemioticLatticePopulator<Lattice> semiotic_populator(lattice, pron_type);
  PopulateBasePrefixedDigits(FindNumericSpans(lattice->text()),
                             &semiotic_populator);
  semiotic_populator.Finish();
}

TEST(JapanesePopulateBasePrefixedDigitsTest, Binary) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("0b1011"));
  PopulateBasePrefixedDigits(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "0b1011 に_0 しんすー_0 いち_2 ぜろ_1 いち_2 いち_2 0 6 UNK"
            " BASE_PREFIXED_DIGITS\n");
}

TEST(JapanesePopulateBasePrefixedDigitsTest, BinaryOutOfRange) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("0b123"));
  PopulateBasePrefixedDigits(&lattice);
  EXPECT_THAT(lattice.DebugString(), IsEmpty());
}

TEST(JapanesePopulateBasePrefixedDigitsTest, BinaryDecimal) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("1.0b1"));
  PopulateBasePrefixedDigits(&lattice);
  EXPECT_THAT(lattice.DebugString(), IsEmpty());
}

TEST(JapanesePopulateBasePrefixedDigitsTest, Octal) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("0o01713"));
  PopulateBasePrefixedDigits(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "0o01713 はっ_0 しんすー_0 ぜろ_1 いち_2 なな_1 いち_2 さん_0 0 7"
            " UNK BASE_PREFIXED_DIGITS\n");
}

TEST(JapanesePopulateBasePrefixedDigitsTest, OctalOutOfRange) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("0o789"));
  PopulateBasePrefixedDigits(&lattice);
  EXPECT_THAT(lattice.DebugString(), IsEmpty());
}

TEST(JapanesePopulateBasePrefixedDigitsTest, Hexadecimal) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("0x3fe1"));
  PopulateBasePrefixedDigits(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "0x3fe1 じゅーろく_0 しんすー_0 さん_0 えふ_1 いー_1 いち_2 0 6"
            " UNK BASE_PREFIXED_DIGITS\n");
}

TEST(JapanesePopulateBasePrefixedDigitsTest, HexadecimalLettersOnly) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("0xFF"));
  PopulateBasePrefixedDigits(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "0xFF じゅーろく_0 しんすー_0 えふ_1 えふ_1 0 4"
            " UNK BASE_PREFIXED_DIGITS\n");
}

TEST(JapanesePopulateBasePrefixedDigitsTest, HexadecimalOutOfRange) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("0xFGH"));
  PopulateBasePrefixedDigits(&lattice);
  EXPECT_THAT(lattice.DebugString(), IsEmpty());
}

TEST(JapanesePopulateBasePrefixedDigitsTest, DisallowedContext) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("0xFF0xFF"));
  PopulateBasePrefixedDigits(&lattice);
  EXPECT_THAT(lattice.DebugString(), IsEmpty());
}

}  // namespace
}  // namespace mecari
