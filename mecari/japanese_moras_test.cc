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

#include "mecari/japanese_moras.h"

#include <string>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::testing::ElementsAre;

TEST(MoraIteratorTest, Basic) {
  const MoraIterator begin{"きょうと", MoraIterator::kOmitNonMora};
  MoraIterator it = begin;
  EXPECT_EQ(*it, "きょ");
  EXPECT_EQ(it++, begin);
  EXPECT_NE(it, begin);
  EXPECT_EQ(*it, "う");
  ++it;
  EXPECT_EQ(*it, "と");
  EXPECT_FALSE(it.AtEnd());
  ++it;
  EXPECT_EQ(it, MoraIterator{});
  EXPECT_TRUE(it.AtEnd());
}

TEST(SplitIntoMorasTest, Basic) {
  constexpr auto split = [](absl::string_view str,
                            MoraIterator::NonMoraHandling non_mora_handling =
                                MoraIterator::kOmitNonMora) {
    return absl::StrJoin(SplitIntoMoras(str, non_mora_handling), " ");
  };

  EXPECT_EQ(split("あいう"), "あ い う");
  EXPECT_EQ(split(""), "");
  EXPECT_EQ(split("あaいbう"), "あ い う");
  EXPECT_EQ(
      split("あaいbう", MoraIterator::kYieldNonMoraAsIndividualCodePoints),
      "あ a い b う");
  EXPECT_EQ(split("abc"), "");
  EXPECT_EQ(split("abc", MoraIterator::kYieldNonMoraAsIndividualCodePoints),
            "a b c");
  EXPECT_EQ(split("abc", MoraIterator::kYieldNonMoraAsContiguousSpans), "abc");
  EXPECT_EQ(split("きょーと"), "きょ ー と");
  EXPECT_EQ(split("きょーと大学"), "きょ ー と");
  EXPECT_EQ(
      split("きょーと大学", MoraIterator::kYieldNonMoraAsIndividualCodePoints),
      "きょ ー と 大 学");
  EXPECT_EQ(split("きょーと大学", MoraIterator::kYieldNonMoraAsContiguousSpans),
            "きょ ー と 大学");
  EXPECT_EQ(split("あぁいぃうぅえぇおぉきゃきゅきょ"),
            "あぁ いぃ うぅ えぇ おぉ きゃ きゅ きょ");
  EXPECT_EQ(split("しーくゎーさー"), "し ー くゎ ー さ ー");
  EXPECT_EQ(split("しーくゎさー"), "し ー くゎ さ ー");
  EXPECT_EQ(split("きょうと"), "きょ う と");
  EXPECT_EQ(split("ふぁーむ"), "ふぁ ー む");
  EXPECT_EQ(split("けゔぃん"), "け ゔぃ ん");
  EXPECT_EQ(split("ぐぁ"), "ぐぁ");
  EXPECT_EQ(split("きぉぅば"), "きぉ ぅ ば");
  EXPECT_EQ(split("ゔぃっち"), "ゔぃ っ ち");
  EXPECT_EQ(split("びっち"), "び っ ち");
  EXPECT_EQ(split("とぅ"), "とぅ");
  EXPECT_EQ(split("おまえぇ"), "お ま えぇ");

  // When there are no valid moras before these non-mora words,
  // do not concatenate them.
  EXPECT_EQ(split("ぁぃぅぇぉゃゅょ"), "ぁ ぃ ぅ ぇ ぉ ゃ ゅ ょ");
  EXPECT_EQ(split("だいがくいん"), "だ い が く い ん");
  EXPECT_EQ(split("かたぁい"), "か たぁ い");
  EXPECT_EQ(split("きゃぃっぉ"), "きゃ ぃ っ ぉ");
  EXPECT_EQ(split("んぃ"), "ん ぃ");
  EXPECT_EQ(split("くぉーと"), "くぉ ー と");
  EXPECT_EQ(split("ふぇぁ"), "ふぇ ぁ");
}

TEST(AppendAsMorasTest, AttachesYoonToExistingPron) {
  // Tests attachment to the existing pron.
  std::vector<std::string> results = {"ふ"};
  AppendAsMoras("ぁ", /*keep_all_chars=*/true, &results);
  EXPECT_THAT(results, ElementsAre("ふぁ"));
}

TEST(AppendAsMorasTest, DoesNotAttachYoonToTerminalKana) {
  std::vector<std::string> results = {"ん"};
  AppendAsMoras("ぁ", /*keep_all_chars=*/true, &results);
  EXPECT_THAT(results, ElementsAre("ん", "ぁ"));
}

TEST(AppendAsMorasTest, DoesNotAttachYoonToNonKana) {
  std::vector<std::string> results = {"A"};
  AppendAsMoras("ぁ", /*keep_all_chars=*/true, &results);
  EXPECT_THAT(results, ElementsAre("A", "ぁ"));
}

TEST(LengthInMoraTest, Basic) {
  EXPECT_EQ(LengthInMora(""), 0);
  EXPECT_EQ(LengthInMora("あ"), 1);
  EXPECT_EQ(LengthInMora("しゃ"), 1);
  EXPECT_EQ(LengthInMora("ゑ"), 1);
  EXPECT_EQ(LengthInMora("っ"), 1);
  EXPECT_EQ(LengthInMora("ー"), 1);
  EXPECT_EQ(LengthInMora("あー"), 2);
  EXPECT_EQ(LengthInMora("ざっ"), 2);
  EXPECT_EQ(LengthInMora("しゃーぷ"), 3);
  EXPECT_EQ(LengthInMora("きょうと"), 3);
  EXPECT_EQ(LengthInMora("ぐーぐるどっとこむ"), 9);
}

}  // namespace
}  // namespace mecari
