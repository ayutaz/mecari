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

#include "mecari/pitch_accent/japanese_corpus_pitch_accent.h"

#include "absl/status/status_matchers.h"
#include "absl/strings/str_cat.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/special_prons.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

TEST(IsPronAccentAnnotationAllowedTest, AnnotatedSentence) {
  AnnotatedSentence s;
  EXPECT_FALSE(IsPronAccentAnnotationAllowed(s));

  auto* token = s.add_tokens();
  EXPECT_FALSE(IsPronAccentAnnotationAllowed(s));

  auto* pron = token->add_pron_parts();
  EXPECT_FALSE(IsPronAccentAnnotationAllowed(s));

  pron->mutable_accent();
  EXPECT_TRUE(IsPronAccentAnnotationAllowed(s));
}

TEST(IsPronAccentAnnotationAllowedTest, Token) {
  Token token;
  auto* pron_part = token.add_pron_parts();

  pron_part->set_pron("あ");
  EXPECT_TRUE(IsPronAccentAnnotationAllowed(*pron_part));

  pron_part->set_pron(absl::StrCat(kAnySil, "-test"));
  EXPECT_FALSE(IsPronAccentAnnotationAllowed(*pron_part));

  pron_part->set_pron(kUnkPron);
  EXPECT_FALSE(IsPronAccentAnnotationAllowed(*pron_part));

  pron_part->set_pron(kEmptyPron);
  EXPECT_FALSE(IsPronAccentAnnotationAllowed(*pron_part));
}

TEST(PopulateFlatAccentsInPronPartsTest, BasicTest) {
  Token token;
  token.add_pron_parts()->set_pron("あ");
  token.add_pron_parts()->set_pron(kAnySil);
  PopulateFlatAccentsInPronParts(token.mutable_pron_parts());
  EXPECT_TRUE(token.pron_parts(0).has_accent());
  EXPECT_FALSE(token.pron_parts(1).has_accent());
}

}  // namespace
}  // namespace mecari
