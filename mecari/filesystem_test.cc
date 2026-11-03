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

#include "mecari/filesystem.h"

#include <cstddef>
#include <string>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/test.pb.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::IsOkAndHolds;

TEST(FilesystemTest, DefaultFilesystemTest) {
  const std::vector<std::string> kData = {
      "This"
      "is"
      "a"
      "test"};

  {
    auto output = filesystem::NewWritableFile(
        absl::StrCat(::testing::TempDir(), "/test_file"));
    for (std::size_t i = 0; i < kData.size(); ++i) {
      output->WriteLine(kData[i]);
    }
  }

  {
    auto input = filesystem::NewReadableFile(
        absl::StrCat(::testing::TempDir(), "/test_file"));
    std::string line;
    for (std::size_t i = 0; i < kData.size(); ++i) {
      EXPECT_TRUE(input->ReadLine(&line));
      EXPECT_EQ(kData[i], line);
    }
    EXPECT_FALSE(input->ReadLine(&line));
  }

  {
    auto input = filesystem::NewReadableFile(
        absl::StrCat(::testing::TempDir(), "/test_file"));
    std::string buf;
    EXPECT_TRUE(input->ReadAll(&buf));
    EXPECT_EQ(buf, absl::StrJoin(kData, "\n") + "\n");
  }
}

TEST(FilesystemTest, SetGetContentsTest) {
  absl::string_view str = "This is a test.";
  const auto filename = absl::StrCat(::testing::TempDir(), "/test_file2");

  std::string input;
  ABSL_EXPECT_OK(filesystem::SetContents(filename, str));
  ABSL_EXPECT_OK(filesystem::GetContents(filename, &input));
  EXPECT_EQ(input, str);
}

TEST(FilesystemTest, GetTextProtoTest) {
  const auto filename = absl::StrCat(::testing::TempDir(), "/test.textproto");
  ABSL_EXPECT_OK(filesystem::SetContents(filename, R"(str: "hello")"));
  {
    TestProto test_proto;
    ABSL_ASSERT_OK(filesystem::GetTextProto(filename, &test_proto));
    EXPECT_EQ(test_proto.str(), "hello");
  }
  {
    ABSL_ASSERT_OK_AND_ASSIGN(const auto test_proto,
                              filesystem::GetTextProto<TestProto>(filename));
    EXPECT_EQ(test_proto.str(), "hello");
  }
}

TEST(FilesystemTest, GetBinaryProtoTest) {
  const auto filename = absl::StrCat(::testing::TempDir(), "/test.pb");
  TestProto test_proto;
  test_proto.set_str("hello");
  ABSL_EXPECT_OK(
      filesystem::SetContents(filename, test_proto.SerializeAsString()));
  {
    TestProto test_proto;
    ABSL_ASSERT_OK(filesystem::GetBinaryProto(filename, &test_proto));
    EXPECT_EQ(test_proto.str(), "hello");
  }
  {
    ABSL_ASSERT_OK_AND_ASSIGN(const auto test_proto,
                              filesystem::GetBinaryProto<TestProto>(filename));
    EXPECT_EQ(test_proto.str(), "hello");
  }
}

TEST(FilesystemTest, ExistsTest) {
  const std::string path = absl::StrCat(::testing::TempDir(), "/test.txt");
  ABSL_ASSERT_OK(filesystem::SetContents(path, "\n"));
  EXPECT_THAT(filesystem::Exists(path), IsOkAndHolds(true));
  EXPECT_THAT(
      filesystem::Exists(absl::StrCat(::testing::TempDir(), "/does-not-exist")),
      absl_testing::IsOkAndHolds(false));
}

TEST(FilesystemTest, DeleteTest) {
  const std::string path =
      absl::StrCat(::testing::TempDir(), "/delete-test.txt");
  ABSL_ASSERT_OK(filesystem::SetContents(path, "\n"));
  ABSL_EXPECT_OK(filesystem::Delete(path));
  EXPECT_THAT(filesystem::Exists(path), absl_testing::IsOkAndHolds(false));
}

}  // namespace
}  // namespace mecari
