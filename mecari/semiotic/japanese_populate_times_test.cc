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

#include "mecari/semiotic/japanese_populate_times.h"

#include <string>

#include "absl/log/check.h"
#include "absl/status/status_matchers.h"
#include "flatbuffers/buffer.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/base_japanese_lattice.h"
#include "mecari/base_japanese_node.h"
#include "mecari/filesystem.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_numeric_spans.h"
#include "mecari/semiotic/japanese_semiotic_populator.h"
#include "mecari/semiotic/time_zone_data/time_zone_data.h"
#include "mecari/semiotic/time_zone_data/time_zone_data.lite.fbs.h"
#include "mecari/testing/get_runfiles_dir.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

const TimeZoneDataBuffer& GetTimeZoneDataBuffer() {
  static std::string* const kData = []() {
    auto* data = new std::string();
    CHECK_OK(
        filesystem::GetContents(::mecari::testing::GetDataDependencyFilepath(
                                    "mecari/mecari/semiotic/time_zone_data/"
                                    "time_zone_data_ja_jp.bin"),
                                data, /*is_binary=*/true));
    return data;
  }();
  return *flatbuffers::GetRoot<TimeZoneDataBuffer>(kData->data());
}

const TimeZoneData& GetTimeZoneData() {
  static const auto* const kData = new TimeZoneData(&GetTimeZoneDataBuffer());
  return *kData;
}

using Node = BaseJapaneseNode<BaseJapaneseSubNode>;
using Allocator = BaseJapaneseLatticeAllocator<Node>;
class Lattice : public BaseJapaneseLattice<Lattice, Node, Allocator> {};

void PopulateTimes(Lattice* lattice) {
  SemioticLatticePopulator<Lattice> semiotic_populator(lattice,
                                                       PronType::kProns);
  PopulateTimes(&GetTimeZoneData(), FindNumericSpans(lattice->text()),
                &semiotic_populator);
  semiotic_populator.Finish();
}

TEST(JapanesePopulateTimesTest, BasicTest) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("15:30"));
  PopulateTimes(&lattice);
  EXPECT_EQ(
      lattice.DebugString(),
      "15:30 じゅー_1 ご_1 じ_0 さん_0 じゅっ_0 ぷん_0 0 5 UNK TIME_OF_DAY_24\n"
      "15:30 ごご_1 さん_0 じ_0 さん_0 じゅっ_0 ぷん_0 0 5 UNK"
      " TIME_OF_DAY_12\n");
}

TEST(JapanesePopulateTimesTest, SupportsLatinPeriodAMPrefix) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("AM 2:30"));
  PopulateTimes(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "AM 2:30 ごぜん_1 に_1 じ_0 さん_0 じゅっ_0 ぷん_0 0 7 UNK"
            " TIME_OF_DAY_12\n");
}

TEST(JapanesePopulateTimesTest, SupportsLatinPeriodPMPrefix) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("PM 2:30"));
  PopulateTimes(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "PM 2:30 ごご_1 に_1 じ_0 さん_0 じゅっ_0 ぷん_0 0 7 UNK"
            " TIME_OF_DAY_12\n");
}

TEST(JapanesePopulateTimesTest, SupportsLatinPeriodAMSuffix) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("2:30 AM"));
  PopulateTimes(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "2:30 AM ごぜん_1 に_1 じ_0 さん_0 じゅっ_0 ぷん_0 0 7 UNK"
            " TIME_OF_DAY_12\n");
}

TEST(JapanesePopulateTimesTest, SupportsLatinPeriodPMSuffix) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("2:30 PM"));
  PopulateTimes(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "2:30 PM ごご_1 に_1 じ_0 さん_0 じゅっ_0 ぷん_0 0 7 UNK"
            " TIME_OF_DAY_12\n");
}

TEST(JapanesePopulateTimesTest, Supports24hWithLatinPeriodPMSuffix) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("14:30 PM"));
  PopulateTimes(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "14:30 PM ごご_1 に_1 じ_0 さん_0 じゅっ_0 ぷん_0 0 8 UNK"
            " TIME_OF_DAY_12\n");
}

TEST(JapanesePopulateTimesTest, AvoidsRedundant12h) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("ごご12:30"));
  PopulateTimes(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "12:30 じゅー_1 に_1 じ_0 さん_0 じゅっ_0 ぷん_0 2 7 UNK"
            " TIME_OF_DAY_24\n");
}

TEST(JapanesePopulateTimesTest, SupportsHoursLargerThan24) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("26:00"));
  PopulateTimes(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "26:00 に_1 じゅー_1 ろく_2 じ_0 0 5 UNK TIME_OF_DAY_24\n"
            "26:00 ごぜん_1 に_1 じ_0 0 5 UNK TIME_OF_DAY_12\n");
}

TEST(JapanesePopulateTimesTest, Seconds) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("22:59:11"));
  PopulateTimes(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "22:59:11 に_1 じゅー_1 に_1 じ_0 ご_1 じゅー_1 きゅー_1 ふん_0"
            " じゅー_1 いち_2 びょー_1 0 8 UNK TIME_OF_DAY_24\n"
            "22:59:11 ごご_1 じゅー_1 じ_0 ご_1 じゅー_1 きゅー_1 ふん_0"
            " じゅー_1 いち_2 びょー_1 0 8 UNK TIME_OF_DAY_12\n");
}

TEST(JapanesePopulateTimesTest, SecondsWithDot) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("22:59.11"));
  PopulateTimes(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "22:59.11 に_1 じゅー_1 に_1 じ_0 ご_1 じゅー_1 きゅー_1 ふん_0"
            " じゅー_1 いち_2 びょー_1 0 8 UNK TIME_OF_DAY_24\n"
            "22:59.11 ごご_1 じゅー_1 じ_0 ご_1 じゅー_1 きゅー_1 ふん_0"
            " じゅー_1 いち_2 びょー_1 0 8 UNK TIME_OF_DAY_12\n");
}

TEST(JapanesePopulateTimesTest, TimeZoneJST) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("12:30 JST"));
  PopulateTimes(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "12:30 JST にほん_2 ひょーじゅんじ_3 じゅー_1 に_1 じ_0 さん_0"
            " じゅっ_0 ぷん_0 0 9 UNK TIME_OF_DAY_24\n");
}

TEST(JapanesePopulateTimesTest, TimeZoneGmtPlusOne) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("12:30 GMT+1"));
  PopulateTimes(&lattice);
  EXPECT_EQ(
      lattice.DebugString(),
      "12:30 GMT+1 ぐりにっじ_3 ひょーじゅんじ_3 ぷらす_0 いち_2 じゅー_1 に_1"
      " じ_0 さん_0 じゅっ_0 ぷん_0 0 11 UNK TIME_OF_DAY_24\n");
}

TEST(JapanesePopulateTimesTest, ColonBefore) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("Time:12:00"));
  PopulateTimes(&lattice);
  EXPECT_EQ(lattice.DebugString(),
            "12:00 じゅー_1 に_1 じ_0 5 10 UNK TIME_OF_DAY_24\n"
            "12:00 ごぜん_1 じゅー_1 に_1 じ_0 5 10 UNK TIME_OF_DAY_12\n");
}

TEST(JapanesePopulateTimesTest, DigitAndColonBefore) {
  Lattice lattice;
  ABSL_ASSERT_OK(lattice.SetText("99:10:10"));
  PopulateTimes(&lattice);
  EXPECT_EQ(lattice.DebugString(), "");
}

}  // namespace
}  // namespace mecari
