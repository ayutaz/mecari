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

#include "mecari/pron_converter/convert_to_tenji_reading.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/log/check.h"
#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "flatbuffers/vector.h"
#include "gloop/util/coding/elias_fano/coding.h"
#include "gloop/util/coding/elias_fano/options.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/pron_converter/pron_aligner_data.h"
#include "mecari/pron_converter/pron_aligner_data.lite.fbs.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::IsOkAndHolds;

flatbuffers::FlatBufferBuilder MakeTestPronAlignerDataBuffer() {
  const std::vector<std::pair<absl::string_view, absl::string_view>> kPairs = {
      {"ゑ", "え"}, {"び", "び"}, {"す", "す"}, {"う", "う"},
      {"ゐ", "い"}, {"き", "き"}, {"ー", "ー"}, {"ウ", "う"},
      {"ヰ", "い"}, {"ス", "す"}, {"キ", "き"},
  };
  std::vector<uint64_t> fps;
  fps.reserve(kPairs.size());
  for (const auto& [surface, pron] : kPairs) {
    fps.push_back(
        japanese_pron_aligner::PronAlignerData::Fingerprint(surface, pron));
  }
  absl::c_sort(fps);

  elias_fano::Encoder2 encoder(static_cast<elias_fano::Options::Index>(
      elias_fano::Options::ZEROS | elias_fano::Options::ONES));
  for (const uint64_t fp : fps) {
    CHECK(encoder.Append(fp));
  }
  const absl::string_view encoded_fps = encoder.Finalize();

  flatbuffers::FlatBufferBuilder fbb;
  fbb.ForceVectorAlignment(encoded_fps.size(), sizeof(uint8_t), 8);
  const flatbuffers::Offset<flatbuffers::Vector<uint8_t>> fb_fps =
      fbb.CreateVector(reinterpret_cast<const uint8_t*>(encoded_fps.data()),
                       encoded_fps.size());
  const flatbuffers::Offset<flatbuffers::Vector<uint16_t>> fb_costs =
      fbb.CreateVector<uint16_t>(fps.size(), [](size_t) { return 0; });
  fbb.Finish(
      japanese_pron_aligner::CreatePronAlignerDataFbs(fbb, fb_fps, fb_costs));
  return fbb;
}

TEST(ConvertToTenjiReadingTest, Basic) {
  EXPECT_THAT(ConvertToTenjiReading("とうきょう", "とーきょー"),
              IsOkAndHolds("とーきょー"));
  EXPECT_THAT(ConvertToTenjiReading("へいせい", "へーせー"),
              IsOkAndHolds("へいせい"));
  EXPECT_THAT(ConvertToTenjiReading("おおきい", "おーきー"),
              IsOkAndHolds("おおきい"));
  EXPECT_THAT(ConvertToTenjiReading("じょおう", "じょおー"),
              IsOkAndHolds("じょおー"));
  EXPECT_THAT(ConvertToTenjiReading("おとうさん", "おとーさん"),
              IsOkAndHolds("おとーさん"));
  EXPECT_THAT(ConvertToTenjiReading("おねえさん", "おねーさん"),
              IsOkAndHolds("おねえさん"));
  EXPECT_THAT(ConvertToTenjiReading("いう", "ゆー"), IsOkAndHolds("いう"));
  EXPECT_THAT(ConvertToTenjiReading("おもう", "おもう"),
              IsOkAndHolds("おもう"));
}

TEST(PreserveArchaicWiWeTest, Basic) {
  const flatbuffers::FlatBufferBuilder fbb = MakeTestPronAlignerDataBuffer();
  ABSL_ASSERT_OK_AND_ASSIGN(
      const japanese_pron_aligner::PronAlignerData aligner_data,
      japanese_pron_aligner::PronAlignerData::FromFlatBuffer(
          {fbb.GetBufferPointer(), fbb.GetSize()}));
  {
    std::string pron = "えびす";
    PreserveArchaicWiWe(aligner_data, "ゑびす", pron);
    EXPECT_EQ(pron, "ゑびす");
  }
  {
    std::string pron = "ういすきー";
    PreserveArchaicWiWe(aligner_data, "うゐすきー", pron);
    EXPECT_EQ(pron, "うゐすきー");
  }
  {
    std::string pron = "ういすきー";
    PreserveArchaicWiWe(aligner_data, "ウヰスキー", pron);
    EXPECT_EQ(pron, "うゐすきー");
  }
}

}  // namespace
}  // namespace mecari
