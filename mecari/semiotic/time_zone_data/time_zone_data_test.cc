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

#include "mecari/semiotic/time_zone_data/time_zone_data.h"

#include <cstddef>
#include <optional>
#include <sstream>
#include <string>

#include "absl/container/inlined_vector.h"
#include "absl/log/check.h"
#include "absl/status/status_matchers.h"
#include "flatbuffers/buffer.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/filesystem.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/semiotic/time_zone_data/time_zone_data.lite.fbs.h"
#include "mecari/testing/get_runfiles_dir.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

const TimeZoneDataBuffer& GetDataBuffer() {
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

const TimeZoneData& GetData() {
  static const auto* const kData = new TimeZoneData(&GetDataBuffer());
  return *kData;
}

std::string to_string(const TimeZoneDataBufferEntry* entry) {
  if (entry == nullptr || entry->verbalization() == nullptr ||
      entry->verbalization()->size() == 0)
    return "";
  std::ostringstream os;
  os << entry->verbalization()->Get(0)->str();
  for (std::size_t i = 1; i < entry->verbalization()->size(); ++i) {
    os << " " << entry->verbalization()->Get(i)->str();
  }
  return os.str();
}

TEST(TimeZoneData, MatchingSymbolPrefix) {
  auto match = GetData().MatchPrefix("JST ");
  ASSERT_TRUE(match.has_value());
  EXPECT_EQ(match->matched, "JST");
  EXPECT_EQ(match->symbol, "JST");
  EXPECT_EQ(to_string(match->entry), "にほん_2 ひょーじゅんじ_3");
}

TEST(TimeZoneData, UtcOffset) {
  auto match = GetData().MatchPrefix("UTC+2");
  ASSERT_TRUE(match.has_value());
  EXPECT_EQ(match->matched, "UTC+2");
  EXPECT_EQ(match->symbol, "UTC");
  ASSERT_TRUE(match->utc_offset.has_value());
  EXPECT_EQ(match->utc_offset->surface, "+2");
  EXPECT_EQ(match->utc_offset->positive, true);
  EXPECT_EQ(match->utc_offset->utc_hour, 2);
  EXPECT_EQ(match->utc_offset->utc_minute, std::nullopt);
}

TEST(TimeZoneData, UtcOffsetWithMinutes) {
  auto match = GetData().MatchPrefix("UTC+2:45");
  ASSERT_TRUE(match.has_value());
  EXPECT_EQ(match->matched, "UTC+2:45");
  EXPECT_EQ(match->symbol, "UTC");
  ASSERT_TRUE(match->utc_offset.has_value());
  EXPECT_EQ(match->utc_offset->surface, "+2:45");
  EXPECT_EQ(match->utc_offset->positive, true);
  EXPECT_EQ(match->utc_offset->utc_hour, 2);
  EXPECT_EQ(match->utc_offset->utc_minute, std::make_optional(45));
}

TEST(TimeZoneData, UtcOffsetWithZ) {
  auto match = GetData().MatchPrefix("UTC+2:45.Z");
  ASSERT_TRUE(match.has_value());
  EXPECT_EQ(match->matched, "UTC+2:45.Z");
  EXPECT_EQ(match->symbol, "UTC");
  ASSERT_TRUE(match->utc_offset.has_value());
  EXPECT_EQ(match->utc_offset->surface, "+2:45");
  EXPECT_EQ(match->utc_offset->positive, true);
  EXPECT_EQ(match->utc_offset->utc_hour, 2);
  EXPECT_EQ(match->utc_offset->utc_minute, std::make_optional(45));
}

TEST(TimeZoneData, Spelling) {
  std::optional<TimeZoneData::Match> match = GetData().MatchPrefix("JST ");
  ASSERT_TRUE(match.has_value());
  ASSERT_EQ(match->matched, "JST");
  absl::InlinedVector<PronAndLexAccent, 4> verbalization =
      TimeZoneData::GetJapaneseVerbalization(match->entry);
  ASSERT_EQ(verbalization.size(), 2);
  EXPECT_EQ(verbalization[0].spelling, "日本");
  EXPECT_EQ(verbalization[1].spelling, "標準時");
}

}  // namespace
}  // namespace mecari
