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

#include "mecari/semiotic/japanese_populate_dates.h"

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

void PopulateDates(Lattice* lattice, PronType pron_type = PronType::kProns) {
  SemioticLatticePopulator<Lattice> semiotic_populator(lattice, pron_type);
  PopulateDates(FindNumericSpans(lattice->text()), &semiotic_populator);
  semiotic_populator.Finish();
}

TEST(JapanesePopulateDatesTest, AllFormats) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("09/10/11"));
  PopulateDates(&lattice);
  EXPECT_EQ(
      "09/10/11 きゅー_1 ねん_0 じゅー_1 がつ_0 じゅー_0 いち_0 にち_0 0 8 UNK"
      " DATE_YMD\n"
      "09/10/11 じゅー_1 いち_2 ねん_0 じゅー_1 がつ_0 ここの_0 か_0 0 8 UNK"
      " DATE_DMY\n"
      "09/10/11 じゅー_1 いち_2 ねん_0 く_1 がつ_0 とー_0 か_0 0 8 UNK"
      " DATE_MDY\n",
      lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, RegnalYMD) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("大11-10-09"));
  PopulateDates(&lattice);
  EXPECT_EQ(
      "大11-10-09 たいしょー_0 じゅー_1 いち_2 ねん_0 じゅー_1 がつ_0 ここの_0 "
      "か_0 0 9 UNK"
      " DATE_RYMD\n",
      lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, RegnalYMDWithSingleDigitYear) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("H8.01.02"));
  PopulateDates(&lattice);
  EXPECT_EQ(
      "H8.01.02 へーせー_1 はち_2 ねん_0 いち_2 がつ_0 ふつ_1 か_0 0 8 UNK"
      " DATE_RYMD\n",
      lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, RegnalYMDJaSingleDigits) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("昭6.1.1"));
  PopulateDates(&lattice);
  EXPECT_EQ(
      "昭6.1.1 しょーわ_0 ろく_2 ねん_0 いち_2 がつ_0 ついたち_4 0 6 UNK"
      " DATE_RYMD\n",
      lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, ConsecutiveRegnalEras) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("明1.02.03明10.10.10"));
  PopulateDates(&lattice);
  EXPECT_EQ(
      "明1.02.03 めーじ_1 いち_2 ねん_0 に_1 がつ_0 みっ_0 か_0 0 8 UNK "
      "DATE_RYMD\n"
      "明10.10.10 めーじ_1 じゅー_1 ねん_0 じゅー_1 がつ_0 とー_0 か_0 8 17 "
      "UNK DATE_RYMD\n",
      lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, NonRegnalYMD_LeftContextIsLatin) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("HH8.01.02"));
  PopulateDates(&lattice);
  EXPECT_EQ(
      "8.01.02 に_1 ねん_0 いち_2 がつ_0 よー_0 か_0 2 9 UNK"
      " DATE_DMY\n"
      "8.01.02 に_1 ねん_0 はち_2 がつ_0 ついたち_4 2 9 UNK"
      " DATE_MDY\n",
      lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, AllFormats_RepeatedDigits) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("09/09/09"));
  PopulateDates(&lattice);
  EXPECT_EQ(
      "09/09/09 きゅー_1 ねん_0 く_1 がつ_0 ここの_0 か_0 0 8 UNK"
      " DATE_YMD\n"
      "09/09/09 きゅー_1 ねん_0 く_1 がつ_0 ここの_0 か_0 0 8 UNK"
      " DATE_DMY\n"
      "09/09/09 きゅー_1 ねん_0 く_1 がつ_0 ここの_0 か_0 0 8 UNK"
      " DATE_MDY\n",
      lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, YearMDOrDM) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("2018/01/02"));
  PopulateDates(&lattice);
  EXPECT_EQ(
      "2018/01/02 にせん_2 じゅー_1 はち_2 ねん_0 いち_2 がつ_0 ふつ_1 か_0"
      " 0 10 UNK DATE_YMD\n",
      lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, NonDate_TwoDigitYearMonth) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("51/02"));
  PopulateDates(&lattice);
  EXPECT_EQ("", lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, FourDigitYearMonth) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("1951/02"));
  PopulateDates(&lattice);
  EXPECT_EQ(
      "1951/02 せん_1 きゅーひゃく_1 ご_1 じゅー_1 いち_2 ねん_0 に_1 がつ_0"
      " 0 7 UNK DATE_YM\n",
      lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, MonthDay) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("01/20"));
  PopulateDates(&lattice);
  EXPECT_EQ(
      "01/20 いち_2 がつ_0 はつか_0 0 5 UNK DATE_MD\n"
      "01/20 に_1 じゅー_1 ねん_0 いち_2 がつ_0 0 5 UNK DATE_MY\n",
      lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, MonthDaySingleDigits) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("1/4"));
  PopulateDates(&lattice);
  EXPECT_EQ("1/4 いち_2 がつ_0 よっ_0 か_0 0 3 UNK DATE_MD\n",
            lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, DayMonth) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("20.05"));
  PopulateDates(&lattice);
  EXPECT_EQ("20.05 ご_1 がつ_0 はつか_0 0 5 UNK DATE_DM\n",
            lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, Date_SeparatorContext) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("/20/05/"));
  PopulateDates(&lattice);
  EXPECT_EQ("20/05 ご_1 がつ_0 はつか_0 1 6 UNK DATE_DM\n",
            lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, NonDate_SeparatorContextWithNum) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("1/20/05/2"));
  PopulateDates(&lattice);
  EXPECT_EQ("", lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, TwoPartDate_MixedSeparators) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("27/05-23:00"));
  PopulateDates(&lattice);
  EXPECT_EQ("27/05 ご_1 がつ_0 に_0 じゅー_0 しち_0 にち_0 0 5 UNK DATE_DM\n",
            lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, NonDate_ColonNumberContext) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("19:00-20:00"));
  PopulateDates(&lattice);
  EXPECT_EQ("", lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, NonDate_AllSingleDigits) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("1/2/3"));
  PopulateDates(&lattice);
  EXPECT_EQ("", lattice.DebugString());
}

TEST(JapanesePopulateDatesTest, YearsList) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("1962、1967、1972、1980"));
  PopulateDates(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "1962、1967、1972、1980 せん_1 きゅーひゃく_1 ろく_2 じゅー_1 に_1 "
            "sil-s せん_1 きゅーひゃく_1 ろく_2 じゅー_1 なな_1 sil-s せん_1 "
            "きゅーひゃく_1 なな_1 じゅー_1 に_1 sil-s せん_1 きゅーひゃく_1 "
            "はち_2 じゅー_1 0 19 UNK YEARS_LIST\n");
}

}  // namespace
}  // namespace mecari
