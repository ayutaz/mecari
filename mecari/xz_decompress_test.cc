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

#include "mecari/xz_decompress.h"

#include <cstdint>
#include <iterator>
#include <string>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

TEST(XzDecompressTest, BasicTest) {
  constexpr std::uint8_t kCompressed[] = {
      253, 55,  122, 88,  90,  0,   0,   4,   230, 214, 180, 70, 2,   0,   33,
      1,   22,  0,   0,   0,   116, 47,  229, 163, 1,   0,   3,  116, 101, 115,
      116, 0,   165, 117, 12,  193, 167, 253, 21,  250, 0,   1,  28,  4,   111,
      44,  156, 193, 31,  182, 243, 125, 1,   0,   0,   0,   0,  4,   89,  90};
  constexpr char kExpectedDecompressed[] = "test";

  std::string decompressed;
  ABSL_EXPECT_OK(XzDecompress(
      absl::string_view(reinterpret_cast<const char*>(kCompressed),
                        std::size(kCompressed) * sizeof(kCompressed[0])),
      &decompressed));
  EXPECT_EQ(decompressed, kExpectedDecompressed);
}
}  // namespace

}  // namespace mecari
