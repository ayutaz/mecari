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

#include "mecari/mcorpus/cst_parse.h"

#include <optional>

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/mcorpus/cst.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mcorpus {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::testing::Not;

TEST(ParseLineToCstTest, SingleUnannotatedToken) {
  EXPECT_THAT(ParseLineToCst("割り"),
              IsOkAndHolds(Cst::Line{{{Cst::TokenUnannotated{"割り"}}}}));
}

TEST(ParseLineToCstTest, SingleTokenWithPron_ImplicitSpan) {
  EXPECT_THAT(ParseLineToCst("箸{はし}"),
              IsOkAndHolds(Cst::Line{{{Cst::TokenWithPron{
                  "箸", "はし", /*explicit_span=*/false}}}}));
}

TEST(ParseLineToCstTest, SingleTokenWithPron_ExplicitSpan) {
  EXPECT_THAT(ParseLineToCst("[箸]{はし}"),
              IsOkAndHolds(Cst::Line{{{Cst::TokenWithPron{
                  "箸", "はし", /*explicit_span=*/true}}}}));
}

TEST(ParseLineToCstTest, SingleTokenWithPronAndAccent_ImplicitSpan) {
  EXPECT_THAT(ParseLineToCst("箸(^は!し)"),
              IsOkAndHolds(Cst::Line{{{Cst::TokenWithPronAndAccent{
                  "箸", "^は!し", /*explicit_span=*/false}}}}));
}

TEST(ParseLineToCstTest, SingleTokenWithPronAndAccent_ExplicitSpan) {
  EXPECT_THAT(ParseLineToCst("[箸](^は!し)"),
              IsOkAndHolds(Cst::Line{{{Cst::TokenWithPronAndAccent{
                  "箸", "^は!し", /*explicit_span=*/true}}}}));
}

TEST(ParseLineToCstTest, BackslashEscapeAfterPronEnd) {
  EXPECT_THAT(
      ParseLineToCst("日{にち}\\({sil-s}"),
      IsOkAndHolds(Cst::Line{
          {{Cst::TokenWithPron{"日", "にち", /*explicit_span=*/false}},
           {Cst::TokenWithPron{"(", "sil-s", /*explicit_span=*/false}}}}));
}

TEST(ParseLineToCstTest, BasicMultipleTokens) {
  EXPECT_THAT(
      ParseLineToCst("割り[箸]{ばし}だよう(だよ!ー)  # test"),
      IsOkAndHolds(Cst::Line{
          {
              Cst::Token{Cst::TokenUnannotated{"割り"}},
              Cst::Token{
                  Cst::TokenWithPron{"箸", "ばし", /*explicit_span=*/true}},
              Cst::Token{Cst::TokenWithPronAndAccent{"だよう", "だよ!ー",
                                                     /*explicit_span=*/false}},
          },
          Cst::Comment{"  ", " test"}}));
}

TEST(ParseLineToCstTest, BasicSilSpaceAccent) {
  EXPECT_THAT(
      ParseLineToCst("[-]{sil} [テロップ](^て!ろっぷ)"),
      IsOkAndHolds(Cst::Line{{
          Cst::Token{Cst::TokenWithPron{"-", "sil", /*explicit_span=*/true}},
          Cst::Token{Cst::TokenUnannotated{" "}},
          Cst::Token{Cst::TokenWithPronAndAccent{"テロップ", "^て!ろっぷ",
                                                 /*explicit_span=*/true}},
      }}));
}

TEST(ParseLineToCstTest, ErrorExplicitTextWithoutAnnotation) {
  EXPECT_THAT(ParseLineToCst("[a]"), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("[a]b"), Not(IsOk()));
}

TEST(ParseLineToCstTest, ErrorUnclosedParen) {
  EXPECT_THAT(ParseLineToCst("[a"), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("[a # comment"), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("a("), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("a(x"), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("[a](x"), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("[a]("), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("a{"), Not(IsOk()));
}

TEST(ParseLineToCstTest, ErrorMismatchedParen) {
  EXPECT_THAT(ParseLineToCst("[a}"), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("[a)"), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("a(x]"), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("a(x}"), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("a[x)"), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("a[x}"), Not(IsOk()));
  EXPECT_THAT(ParseLineToCst("[a](x]"), Not(IsOk()));
}

TEST(ParseLineToCstTest, ErrorEmptySurfaceAndPron) {
  EXPECT_THAT(ParseLineToCst("[]()"), Not(IsOk()));
}

Cst::Line EmptyCstLine() { return Cst::Line{{}, /*comment=*/std::nullopt}; }

TEST(ParseCorpusToCstTest, Empty) {
  EXPECT_THAT(ParseCorpusToCst(""), IsOkAndHolds(Cst{{}}));
  EXPECT_THAT(ParseCorpusToCst("\n"), IsOkAndHolds(Cst{{EmptyCstLine()}}));
}

TEST(ParseCorpusToCstTest, Basic) {
  constexpr char kInput[] = R"(# Test corpus
A

B # hey

C
)";
  const auto expected = Cst{
      {{{}, Cst::Comment{"", " Test corpus"}},
       Cst::Line{{Cst::Token{Cst::TokenUnannotated{"A"}}},
                 /*comment=*/std::nullopt},
       EmptyCstLine(),
       {{Cst::Token{Cst::TokenUnannotated{"B"}}}, Cst::Comment{" ", " hey"}},
       EmptyCstLine(),
       {{Cst::Token{Cst::TokenUnannotated{"C"}}},
        /*comment=*/std::nullopt}}};
  EXPECT_THAT(ParseCorpusToCst(kInput), IsOkAndHolds(expected));
}

}  // namespace
}  // namespace mcorpus
