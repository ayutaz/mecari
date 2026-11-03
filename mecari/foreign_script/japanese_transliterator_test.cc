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

#include "mecari/foreign_script/japanese_transliterator.h"

#include <memory>
#include <string>
#include <vector>

#include "absl/log/check.h"
#include "absl/status/status_macros.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/analyzer_diagnostics.h"
#include "mecari/base_japanese_lattice.h"
#include "mecari/base_japanese_node.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::testing::ElementsAre;
using ::testing::Not;

using Node = BaseJapaneseNode<BaseJapaneseSubNode>;
using Allocator = BaseJapaneseLatticeAllocator<Node>;
class Lattice : public BaseJapaneseLattice<Lattice, Node, Allocator> {};

const JapaneseTransliterator& GetTransliteratorWithoutData() {
  static const auto* const kTransliterator = []() {
    absl::StatusOr<std::unique_ptr<JapaneseTransliterator>> transliterator =
        JapaneseTransliterator::BuildWithoutData();
    CHECK_OK(transliterator.status());
    return transliterator->release();
  }();
  return *kTransliterator;
}

absl::StatusOr<std::vector<std::string>> TransliterateWithoutData(
    absl::string_view input) {
  Lattice lattice;
  CHECK_OK(lattice.SetText(input));
  Node* node = lattice.Insert(0, lattice.text().size());
  std::string output;
  AnalyzerDiagnostics diagnostics;
  ABSL_RETURN_IF_ERROR(GetTransliteratorWithoutData().Transliterate(
      &lattice, node, &diagnostics));
  std::vector<std::string> result;
  result.reserve(node->subnodes.size());
  for (const auto& subnode : node->subnodes) {
    result.emplace_back();
    PrintPron(&result.back(), subnode);
  }
  return result;
}

TEST(JapaneseTransliteratorWithoutDataTest, TestRomaji) {
  EXPECT_THAT(TransliterateWithoutData("Nihon"),
              IsOkAndHolds(ElementsAre("にほん_1")));
  EXPECT_THAT(TransliterateWithoutData("Ōnishi"),
              IsOkAndHolds(ElementsAre("おーにし_1")));
  EXPECT_THAT(TransliterateWithoutData("vi"),
              IsOkAndHolds(ElementsAre("ゔぃ_1")));
}

TEST(JapaneseTransliteratorWithoutDataTest, TestNonRomajiFails) {
  EXPECT_THAT(TransliterateWithoutData("spa"), Not(IsOk()));
  EXPECT_THAT(TransliterateWithoutData("Netflix"), Not(IsOk()));
  EXPECT_THAT(TransliterateWithoutData("привет"), Not(IsOk()));
  EXPECT_THAT(TransliterateWithoutData(""), Not(IsOk()));
  EXPECT_THAT(GetTransliteratorWithoutData().Transliterate("   ", nullptr),
              Not(IsOk()));
}

}  // namespace
}  // namespace mecari
