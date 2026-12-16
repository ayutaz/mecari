// Copyright 2026 The Mecari Keihan fork contributors.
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

#include "mecari/keihan/tokyo_to_keihan_converter.h"

#include <fstream>
#include <string>
#include <vector>

#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/keihan/tokyo_to_keihan_rules.h"
#include "mecari/testing/get_runfiles_dir.h"

namespace mecari {
namespace {

std::string LabelString(const KeihanLabel& label) {
  return absl::StrCat(label.low_onset ? "L" : "H", label.type);
}

// Golden parity: the labels of the Python converter
// (`keihan_tools.converter_cpp golden`) for all Wiktionary train pairs and
// the converter inputs of the 100 evaluation sentences. Any mismatch fails.
TEST(ConvertTokyoToKeihanLearnedTest, MatchesPythonOnGoldenWords) {
  std::ifstream in(testing::GetDataDependencyFilepath(
      "mecari/mecari/keihan/testdata/converter_golden_words.tsv"));
  ASSERT_TRUE(in.good());
  std::string line;
  int rows = 0;
  std::vector<std::string> mismatches;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    const std::vector<std::string> c = absl::StrSplit(line, '\t');
    ASSERT_EQ(c.size(), 5u) << line;
    int m = 0;
    int acc = 0;
    ASSERT_TRUE(absl::SimpleAtoi(c[2], &m)) << line;
    ASSERT_TRUE(absl::SimpleAtoi(c[3], &acc)) << line;
    const std::string got =
        LabelString(ConvertTokyoToKeihanLearned({c[0], c[1], m, acc}));
    if (got != c[4]) mismatches.push_back(absl::StrCat(line, " -> ", got));
    ++rows;
  }
  EXPECT_GT(rows, 3362);  // The train pairs and the sentence tokens.
  EXPECT_THAT(mismatches, ::testing::IsEmpty());
}

// Never L1 and never a nucleus past the word, whatever the input.
TEST(ConvertTokyoToKeihanLearnedTest, AlwaysValidUenoLabels) {
  const std::vector<std::pair<std::string, std::string>> words = {
      {"雨", "あめ"},
      {"男", "おとこ"},
      {"食べる", "たべる"},
      {"ありがとう", "ありがとー"},
      {"が", "が"},
      {"", ""},
      {"東京都", "とーきょーと"},
      {"ラーメン", "らーめん"}};
  for (const auto& [surface, reading] : words) {
    const int m = KeihanMoraCount(reading);
    for (int acc = 0; acc <= m + 2; ++acc) {
      const KeihanLabel label =
          ConvertTokyoToKeihanLearned({surface, reading, m, acc});
      EXPECT_FALSE(label.low_onset && label.type == 1) << surface << acc;
      EXPECT_GE(label.type, 0) << surface << acc;
      EXPECT_LE(label.type, std::max(m, 0)) << surface << acc;
    }
  }
}

TEST(IsKeihanFunctionSurfaceTest, ParticlesAuxiliariesAndExceptions) {
  for (const char* s : {"が", "を", "に", "で", "て", "から", "まで", "ます",
                        "た", "ない", "です"}) {
    EXPECT_TRUE(IsKeihanFunctionSurface(s)) << s;
  }
  // In the closed list, but mostly a verb (する) or a suffix inside phrases.
  for (const char* s : {"し", "さ", "雨", "", "東京"}) {
    EXPECT_FALSE(IsKeihanFunctionSurface(s)) << s;
  }
}

TEST(KeihanMoraCountTest, SmallKanaAndSpacesAreNotMoras) {
  EXPECT_EQ(KeihanMoraCount("きょー"), 2);
  EXPECT_EQ(KeihanMoraCount("がっこー"), 4);
  EXPECT_EQ(KeihanMoraCount("めぇ"), 1);
  EXPECT_EQ(KeihanMoraCount("ちゅ ーしゃ"), 3);
  EXPECT_EQ(KeihanMoraCount(""), 0);
}

}  // namespace
}  // namespace mecari
