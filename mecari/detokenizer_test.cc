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

#include "mecari/detokenizer.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {

TEST(DetokenizerTest, HasPrecedingSpaceTest) {
  EXPECT_FALSE(HasPrecedingSpace("", ""));
  EXPECT_FALSE(HasPrecedingSpace("", "ab"));
  EXPECT_FALSE(HasPrecedingSpace("ab", ""));

  EXPECT_TRUE(HasPrecedingSpace("ab", "cd"));
  EXPECT_TRUE(HasPrecedingSpace("ab", "01"));
  EXPECT_TRUE(HasPrecedingSpace("ab", "01"));
  EXPECT_TRUE(HasPrecedingSpace(",", "a"));
  EXPECT_FALSE(HasPrecedingSpace("@", "&"));

  EXPECT_FALSE(HasPrecedingSpace("東京", "東京"));
  EXPECT_FALSE(HasPrecedingSpace("東京", "あい"));
  EXPECT_FALSE(HasPrecedingSpace("東京", "アイ"));
  EXPECT_FALSE(HasPrecedingSpace("東京", "ab"));
  EXPECT_FALSE(HasPrecedingSpace("あい", "東京"));
  EXPECT_FALSE(HasPrecedingSpace("あい", "あい"));
  EXPECT_FALSE(HasPrecedingSpace("あい", "アイ"));
  EXPECT_FALSE(HasPrecedingSpace("あい", "ab"));
  EXPECT_FALSE(HasPrecedingSpace("アイ", "東京"));
  EXPECT_FALSE(HasPrecedingSpace("アイ", "あい"));
  EXPECT_FALSE(HasPrecedingSpace("アイ", "アイ"));
  EXPECT_FALSE(HasPrecedingSpace("アイ", "ab"));
  EXPECT_FALSE(HasPrecedingSpace("ab", "東京"));
  EXPECT_FALSE(HasPrecedingSpace("ab", "あい"));
  EXPECT_FALSE(HasPrecedingSpace("ab", "アイ"));
}

TEST(DetokenizerTest, DetokenizeTest) {
  AnnotatedSentence input;
  Token* t1 = input.add_tokens();
  Token* t2 = input.add_tokens();
  Token* t3 = input.add_tokens();

  t1->set_surface("a");
  t2->set_surface("b");
  t3->set_surface("c");
  EXPECT_EQ("abc", Detokenize(input));

  t2->set_has_preceding_space(true);
  t3->set_has_preceding_space(true);
  EXPECT_EQ("a b c", Detokenize(input));

  t3->set_has_preceding_space(false);
  EXPECT_EQ("a bc", Detokenize(input));
}

TEST(DetokenizerTest, DetokenizeInitialSpaceTest) {
  AnnotatedSentence input;
  Token* t = input.add_tokens();
  t->set_surface("a");
  t->set_has_preceding_space(true);
  EXPECT_EQ(" a", Detokenize(input));
}

}  // namespace mecari
