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

#include "mecari/mcorpus/cst_print.h"

#include <optional>
#include <sstream>
#include <string>

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/mcorpus/cst.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mcorpus {
namespace {

template <typename T>
std::string ToString(const T& value) {
  std::ostringstream out;
  out << value;
  return out.str();
}

TEST(TokenUnannotatedTest, Print) {
  EXPECT_EQ(ToString(Cst::TokenUnannotated{R"(abc 箸 []{}()<>#\)"}),
            R"(abc 箸 \[\]\{\}\(\)\<\>\#\\)");
}

TEST(TokenWithPronTest, Print_ImplicitSpan) {
  EXPECT_EQ(ToString(Cst::TokenWithPron{"箸", "はし", /*explicit_span=*/false}),
            "箸{はし}");
}

TEST(TokenWithPronTest, Print_ExplicitSpan) {
  EXPECT_EQ(ToString(Cst::TokenWithPron{"箸", "はし", /*explicit_span=*/true}),
            "[箸]{はし}");
}

TEST(TokenWithPronAndAccentTest, Print_ImplicitSpan) {
  EXPECT_EQ(ToString(Cst::TokenWithPronAndAccent{"箸", "^は!し",
                                                 /*explicit_span=*/false}),
            "箸(^は!し)");
}

TEST(TokenWithPronAndAccentTest, Print_ExplicitSpan) {
  EXPECT_EQ(ToString(Cst::TokenWithPronAndAccent{"箸", "^は!し",
                                                 /*explicit_span=*/true}),
            "[箸](^は!し)");
}

TEST(TokenTest, Print) {
  EXPECT_EQ(
      ToString(Cst::Token{Cst::TokenWithPronAndAccent{"箸", "^は!し",
                                                      /*explicit_span=*/true}}),
      "[箸](^は!し)");
}

TEST(CommentTest, Print) {
  EXPECT_EQ(ToString(Cst::Comment{"  ", " hello"}), "  # hello");
}

TEST(LineTest, Print_HasNoComment) {
  const auto line = Cst::Line{{Cst::Token{Cst::TokenUnannotated{"割り"}}},
                              /*comment=*/std::nullopt};
  EXPECT_EQ(ToString(line), "割り\n");
}

TEST(LineTest, Print_HasAll) {
  const auto line = Cst::Line{
      {
          Cst::Token{Cst::TokenUnannotated{"割り"}},
          Cst::Token{Cst::TokenWithPron{"箸", "ばし", /*explicit_span=*/true}},
          Cst::Token{Cst::TokenWithPronAndAccent{"だよう", "だよ!ー",
                                                 /*explicit_span=*/true}},
      },
      Cst::Comment{"  ", " test"}};
  EXPECT_EQ(ToString(line), "割り[箸]{ばし}[だよう](だよ!ー)  # test\n");
}

TEST(CstTest, Print_Empty) { EXPECT_EQ(ToString(Cst{}), "\n"); }

TEST(CstTest, Print_OneLine) {
  const auto cst = Cst{{{{Cst::Token{Cst::TokenUnannotated{"割り"}}},
                         /*comment=*/std::nullopt}}};
  EXPECT_EQ(ToString(cst), "割り\n");
}

TEST(CstTest, Print_TwoLines) {
  const auto cst = Cst{
      {{{Cst::Token{Cst::TokenUnannotated{"A"}}}, /*comment=*/std::nullopt},
       {{Cst::Token{Cst::TokenUnannotated{"B"}}}, /*comment=*/std::nullopt}}};
  EXPECT_EQ(ToString(cst), "A\nB\n");
}

}  // namespace
}  // namespace mcorpus
