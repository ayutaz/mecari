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

#include "mecari/pron_converter/pron_aligner_data_file_loader.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/log/check.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "flatbuffers/vector.h"
#include "gloop/util/coding/elias_fano/coding.h"
#include "gloop/util/coding/elias_fano/options.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/filesystem.h"
#include "mecari/pron_converter/pron_aligner_data.h"
#include "mecari/pron_converter/pron_aligner_data.lite.fbs.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari::japanese_pron_aligner {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::StatusIs;
using ::testing::Eq;
using ::testing::Optional;

std::string MakeTestPronAlignerFlatBuffer() {
  std::vector<std::pair<uint64_t, uint16_t>> entries = {
      {PronAlignerData::Fingerprint("武", "たけ"), 100},
      {PronAlignerData::Fingerprint("井", "い"), 200},
  };
  absl::c_sort(entries);

  elias_fano::Encoder2 encoder(static_cast<elias_fano::Options::Index>(
      elias_fano::Options::ZEROS | elias_fano::Options::ONES));
  for (const auto& [fp, _] : entries) {
    CHECK(encoder.Append(fp));
  }
  const absl::string_view encoded_fps = encoder.Finalize();

  flatbuffers::FlatBufferBuilder fbb;
  fbb.ForceVectorAlignment(encoded_fps.size(), sizeof(uint8_t), 8);
  const flatbuffers::Offset<flatbuffers::Vector<uint8_t>> fb_fps =
      fbb.CreateVector(reinterpret_cast<const uint8_t*>(encoded_fps.data()),
                       encoded_fps.size());
  const flatbuffers::Offset<flatbuffers::Vector<uint16_t>> fb_costs =
      fbb.CreateVector<uint16_t>(
          entries.size(), [&entries](size_t i) { return entries[i].second; });
  fbb.Finish(CreatePronAlignerDataFbs(fbb, fb_fps, fb_costs));
  return std::string(reinterpret_cast<const char*>(fbb.GetBufferPointer()),
                     fbb.GetSize());
}

TEST(PronAlignerDataFileLoaderTest, LoadValidFlatBufferFromFile) {
  const std::string path =
      absl::StrCat(testing::TempDir(), "/test_pron_aligner.bin");
  ASSERT_THAT(filesystem::SetContents(path, MakeTestPronAlignerFlatBuffer(),
                                      /*is_binary=*/true),
              IsOk());

  ABSL_ASSERT_OK_AND_ASSIGN(OwnedPronAlignerData owned,
                            LoadPronAlignerDataFromFile(path));
  OwnedPronAlignerData moved = std::move(owned);
  EXPECT_THAT(moved.data().GetCost("武", "たけ"), Optional(100));
  EXPECT_THAT(moved.data().GetCost("井", "い"), Optional(200));
  EXPECT_THAT(moved.data().GetCost("東", "とー"), Eq(std::nullopt));
}

TEST(PronAlignerDataFileLoaderTest, RejectsInvalidData) {
  EXPECT_THAT(OwnedPronAlignerData::Build(nullptr),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(
      OwnedPronAlignerData::Build(std::make_unique<std::string>("not a fb")),
      StatusIs(absl::StatusCode::kInvalidArgument));
}

TEST(PronAlignerDataFileLoaderTest, MissingFileReturnsError) {
  EXPECT_FALSE(LoadPronAlignerDataFromFile(
                   absl::StrCat(testing::TempDir(), "/does_not_exist.bin"))
                   .ok());
}

}  // namespace
}  // namespace mecari::japanese_pron_aligner
