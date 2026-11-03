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

#include "mecari/corpus_to_ltsv.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::IsOkAndHolds;

TEST(ToStringTest, PronParts) {
  Token token;
  auto& parts = *token.mutable_pron_parts();
  parts.Add()->set_pron("あ");
  parts.Add()->set_pron("か");
  EXPECT_THAT(ToString(parts), IsOkAndHolds("あ か"));
}

TEST(ToStringTest, PronPartsWithLexAccent) {
  Token token;
  auto& parts = *token.mutable_pron_parts();
  {
    auto* part = parts.Add();
    part->set_pron("あ");
    part->add_lex_accent_type(1);
  }
  {
    auto* part = parts.Add();
    part->set_pron("か");
    part->add_lex_accent_type(0);
    part->add_lex_accent_type(1);
  }
  EXPECT_THAT(ToString(parts), IsOkAndHolds("あ_1 か_0,1"));
}

TEST(ToStringTest, PronPartsWithAccent) {
  Token token;
  auto& parts = *token.mutable_pron_parts();
  {
    auto* part = parts.Add();
    part->set_pron("ぐれぶ");
    auto* accent = part->mutable_accent();
    accent->set_begin_group(true);
    accent->set_type(2);
  }
  {
    auto* part = parts.Add();
    part->set_pron("さん");
    auto* accent = part->mutable_accent();
    accent->set_begin_group(false);
    accent->set_type(0);
  }
  EXPECT_THAT(ToString(parts), IsOkAndHolds("^ぐれ!ぶ >さん"));
}

TEST(ToStringTest, PronPartsWithLexAccentAndAccent) {
  Token token;
  auto& parts = *token.mutable_pron_parts();
  {
    auto* part = parts.Add();
    part->set_pron("ぐれぶ");
    part->add_lex_accent_type(2);
    auto* accent = part->mutable_accent();
    accent->set_begin_group(true);
    accent->set_type(2);
  }
  {
    auto* part = parts.Add();
    part->set_pron("さん");
    part->add_lex_accent_type(1);
    auto* accent = part->mutable_accent();
    accent->set_begin_group(false);
    accent->set_type(0);
  }
  EXPECT_THAT(ToString(parts), IsOkAndHolds("^ぐれ!ぶ_2 >さん_1"));
}

TEST(ToLTSVTest, BasicTest) {
  Token token;
  token.set_surface("✅");
  auto& pron_part = *token.add_pron_parts();
  pron_part.set_pron("ちぇっく");
  pron_part.add_lex_accent_type(1);
  token.add_semiotic_types(Token::INTEGER);
  token.add_tags(Token::TAG_VERBATIM);
  EXPECT_THAT(ToLTSV(token),
              IsOkAndHolds("surface:✅\tpron:ちぇっく_1"
                           "\tsemiotic_types:INTEGER\ttags:VERBATIM"));
}

TEST(ToLTSVTest, ReadingTest) {
  Token token;
  token.set_surface("十");
  {
    auto& pron_part = *token.add_pron_parts();
    pron_part.set_pron("じゅー");
    pron_part.add_lex_accent_type(0);
  }
  {
    auto& reading_part = *token.add_reading_parts();
    reading_part.set_pron("じゅう");
    reading_part.add_lex_accent_type(0);
  }

  EXPECT_THAT(ToLTSV(token),
              IsOkAndHolds("surface:十\tpron:じゅー_0\treading:じゅう_0"));
}

}  // namespace
}  // namespace mecari
