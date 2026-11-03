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

#include "mecari/proto_util.h"

#include <string>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_set.h"
#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "google/protobuf/repeated_field.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::testing::ElementsAre;
using ::testing::IsEmpty;

TEST(ProtoUtilTest, ExtractAndAppendElements) {
  AnnotatedSentence src;
  src.add_tokens()->set_surface("a");
  src.add_tokens()->set_surface("b");

  AnnotatedSentence dst;
  dst.add_tokens()->set_surface("x");

  ExtractAndAppendElements(src.mutable_tokens(), dst.mutable_tokens());

  EXPECT_THAT(src.tokens(), IsEmpty());
  ASSERT_EQ(dst.tokens_size(), 3);
  EXPECT_EQ(dst.tokens(0).surface(), "x");
  EXPECT_EQ(dst.tokens(1).surface(), "a");
  EXPECT_EQ(dst.tokens(2).surface(), "b");
}

TEST(ProtoUtilTest, RemoveAtPreservesOrderAndHandlesUnsortedSet) {
  AnnotatedSentence sentence;
  for (const char* s : {"a", "b", "c", "d", "e"}) {
    sentence.add_tokens()->set_surface(s);
  }

  absl::flat_hash_set<int> to_remove = {3, 1};
  EXPECT_EQ(RemoveAt(sentence.mutable_tokens(), to_remove), 2);

  std::vector<std::string> surfaces;
  for (const Token& t : sentence.tokens()) {
    surfaces.push_back(t.surface());
  }
  EXPECT_THAT(surfaces, ElementsAre("a", "c", "e"));
}

TEST(ProtoUtilTest, RemoveAtEmptyAndAll) {
  AnnotatedSentence sentence;
  sentence.add_tokens()->set_surface("a");
  sentence.add_tokens()->set_surface("b");

  EXPECT_EQ(RemoveAt(sentence.mutable_tokens(), std::vector<int>{}), 0);
  EXPECT_EQ(sentence.tokens_size(), 2);

  EXPECT_EQ(RemoveAt(sentence.mutable_tokens(), std::vector<int>{1, 0, 1}), 2);
  EXPECT_THAT(sentence.tokens(), IsEmpty());
}

TEST(ProtoUtilTest, RemoveSubranges) {
  AnnotatedSentence sentence;
  for (const char* s : {"a", "b", "c", "d", "e", "f"}) {
    sentence.add_tokens()->set_surface(s);
  }

  std::vector<std::pair<int, int>> subranges = {{1, 3}, {2, 2}, {4, 6}};
  EXPECT_EQ(RemoveSubranges(sentence.mutable_tokens(), subranges), 4);

  std::vector<std::string> surfaces;
  for (const Token& t : sentence.tokens()) {
    surfaces.push_back(t.surface());
  }
  EXPECT_THAT(surfaces, ElementsAre("a", "d"));
}

TEST(ProtoUtilTest, SortAndUnique) {
  google::protobuf::RepeatedField<int> values;
  for (int v : {3, 1, 2, 3, 1, 4}) {
    values.Add(v);
  }
  SortAndUnique(&values);
  EXPECT_THAT(values, ElementsAre(1, 2, 3, 4));
}

}  // namespace
}  // namespace mecari
