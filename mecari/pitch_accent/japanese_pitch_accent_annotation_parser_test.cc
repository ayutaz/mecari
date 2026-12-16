// Copyright 2026 Google LLC.
// Modified 2026 by The Mecari Keihan fork contributors.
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

#include "mecari/pitch_accent/japanese_pitch_accent_annotation_parser.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "mecari/pitch_accent/japanese_corpus_pitch_accent.h"
#include "mecari/testing/parse_text_proto.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::IsOk;
using ::mecari::ParseTextProtoOrDie;
using ::protobuf_matchers::EqualsProto;
using ::testing::IsEmpty;
using ::testing::Not;

TEST(ParsePronWithLexicalAccentsTest, SinglePart_NoAccent) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithLexicalAccents("のう", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(
                pron_parts { pron: "のう" }
              )pb"));
}

TEST(ParsePronWithLexicalAccentsTest, SinglePart_NoAccent_Spelling) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithLexicalAccents("のう/ノウ", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(
                pron_parts { pron: "のう" spelling: "ノウ" }
              )pb"));
}

TEST(ParsePronPartWithLexicalAccentsTest, SinglePart_NoAccent_Spelling) {
  PronAndLexAccents out;
  ABSL_ASSERT_OK(ParsePronPartWithLexicalAccents("ひゃくとー/百十", &out));
  EXPECT_EQ(out.pron, "ひゃくとー");
  EXPECT_THAT(out.accents, IsEmpty());
  EXPECT_EQ(out.spelling, "百十");
}

TEST(ParsePronWithLexicalAccentsTest, SinglePart_SingleAccent) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithLexicalAccents("のう_1", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(
                pron_parts { pron: "のう" lex_accent_type: 1 }
              )pb"));
}

TEST(ParsePronWithLexicalAccentsTest, SinglePart_SingleAccent_Spelling) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithLexicalAccents("のう_1/ノウ", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(
                pron_parts { pron: "のう" lex_accent_type: 1 spelling: "ノウ" }
              )pb"));
}

TEST(ParsePronWithLexicalAccentsTest, SinglePart_TwoAccents) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithLexicalAccents("のう_1,3", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(
                pron_parts {
                  pron: "のう"
                  lex_accent_type: [ 1, 3 ]
                }
              )pb"));
}

TEST(ParsePronWithLexicalAccentsTest, MultipleParts_NoAccents) {
  Token token;
  ABSL_ASSERT_OK(ParsePronWithLexicalAccents("のう あっせんと",
                                             token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(
                pron_parts { pron: "のう" }
                pron_parts { pron: "あっせんと" }
              )pb"));
}

TEST(ParsePronWithLexicalAccentsTest, MultipleParts_OnePartHasAccent) {
  Token token;
  ABSL_ASSERT_OK(ParsePronWithLexicalAccents("のう あっせんと_3,4",
                                             token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(
                pron_parts { pron: "のう" }
                pron_parts {
                  pron: "あっせんと"
                  lex_accent_type: [ 3, 4 ]
                }
              )pb"));
}

TEST(ParsePronWithLexicalAccentsTest, MultipleParts_AllPartsHaveAccent) {
  Token token;
  ABSL_ASSERT_OK(ParsePronWithLexicalAccents("のう_0,1 あっせんと_3,4",
                                             token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(
                pron_parts {
                  pron: "のう"
                  lex_accent_type: [ 0, 1 ]
                }
                pron_parts {
                  pron: "あっせんと"
                  lex_accent_type: [ 3, 4 ]
                }
              )pb"));
}

TEST(ParsePronWithLexicalAccentsTest, Invalid_UnderscoreWithoutAccents) {
  Token token;
  EXPECT_THAT(ParsePronWithLexicalAccents("のう_", token.mutable_pron_parts()),
              Not(IsOk()));
}

TEST(ParsePronWithLexicalAccentsTest, Invalid_NonNumberAfterUnderscore) {
  Token token;
  EXPECT_THAT(ParsePronWithLexicalAccents("のう_x", token.mutable_pron_parts()),
              Not(IsOk()));
}

TEST(ParsePronWithLexicalAccentsTest, Invalid_NonNumberAfterAccent) {
  Token token;
  EXPECT_THAT(
      ParsePronWithLexicalAccents("のう_1x", token.mutable_pron_parts()),
      Not(IsOk()));
  EXPECT_THAT(
      ParsePronWithLexicalAccents("のう_1,x", token.mutable_pron_parts()),
      Not(IsOk()));
}

TEST(ParsePronWithLexicalAccentsTest, Invalid_InlineAccent) {
  Token token;
  EXPECT_THAT(
      ParsePronWithLexicalAccents("^きょう!と", token.mutable_pron_parts()),
      Not(IsOk()));
}

TEST(ParsePronWithInlineAccentsTest, SinglePart_Flat) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithInlineAccents("はし", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(pron_parts { pron: "はし" })pb"));
}

TEST(ParsePronWithInlineAccentsTest, SinglePart_FlatBegin) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithInlineAccents("^はし", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(pron_parts {
                                        pron: "はし"
                                        accent { begin_group: true }
                                      })pb"));
}

TEST(ParsePronWithInlineAccentsTest, SinglePart_FirstMora) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithInlineAccents("^は!し", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(pron_parts {
                                        pron: "はし"
                                        accent { begin_group: true type: 1 }
                                      })pb"));
}

TEST(ParsePronWithInlineAccentsTest, SinglePart_FirstMora_Spelling) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithInlineAccents("^は!し/橋", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(pron_parts {
                                        pron: "はし"
                                        accent { begin_group: true type: 1 }
                                        spelling: "橋"
                                      })pb"));
}

TEST(ParsePronWithInlineAccentsTest, SinglePart_LastMora) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithInlineAccents("^はし!", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(pron_parts {
                                        pron: "はし"
                                        accent { begin_group: true type: 2 }
                                      })pb"));
}

TEST(ParsePronWithInlineAccentsTest, SinglePart_ThreeMora) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithInlineAccents("^きょう!と", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(pron_parts {
                                        pron: "きょうと"
                                        accent { begin_group: true type: 2 }
                                      })pb"));
}

TEST(ParsePronWithInlineAccentsTest, MultipleParts) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithInlineAccents("^きょう! と", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(pron_parts {
                                        pron: "きょう"
                                        accent { begin_group: true type: 2 }
                                      }
                                      pron_parts { pron: "と" })pb"));
}

TEST(ParsePronWithInlineAccentsTest, MultiplePartsBeginGroupWithoutSpace) {
  Token token;
  ABSL_ASSERT_OK(ParsePronWithInlineAccents("^きょう!^と はし",
                                            token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(pron_parts {
                                        pron: "きょう"
                                        accent { begin_group: true type: 2 }
                                      }
                                      pron_parts {
                                        pron: "と"
                                        accent { begin_group: true }

                                      }
                                      pron_parts { pron: "はし" })pb"));
}

TEST(ParsePronWithInlineAccentsTest, Paralinguistic) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithInlineAccents("<laugh>", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(pron_parts { pron: "<laugh>" })pb"));
}

TEST(ParsePronWithInlineAccentsTest, Invalid_HasLexicalAccent) {
  Token token;
  EXPECT_THAT(
      ParsePronWithInlineAccents("^は!し_1", token.mutable_pron_parts()),
      Not(IsOk()));
}

TEST(ParsePronWithInlineAccentsTest, Invalid_HasMultipleDownPitchPositions) {
  Token token;
  EXPECT_THAT(ParsePronWithInlineAccents("^は!し!", token.mutable_pron_parts()),
              Not(IsOk()));
}

// Keihan-type notation: `^L` is a phrase start with the low-onset register
// (低起式). Plain `^` is the high-onset register (or a Tokyo-type phrase).
TEST(ParsePronWithInlineAccentsTest, KeihanLowOnsetFlat) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithInlineAccents("^Lはし", token.mutable_pron_parts()));
  EXPECT_THAT(token,
              EqualsProto(R"pb(pron_parts {
                                 pron: "はし"
                                 accent { begin_group: true low_onset: true }
                               })pb"));
}

TEST(ParsePronWithInlineAccentsTest, KeihanLowOnsetLastMora) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithInlineAccents("^Lあめ!", token.mutable_pron_parts()));
  EXPECT_THAT(
      token,
      EqualsProto(R"pb(pron_parts {
                         pron: "あめ"
                         accent { begin_group: true type: 2 low_onset: true }
                       })pb"));
}

TEST(ParsePronWithInlineAccentsTest, KeihanDownPitchOnSpecialMora) {
  Token token;
  ABSL_ASSERT_OK(
      ParsePronWithInlineAccents("^いん!ど", token.mutable_pron_parts()));
  EXPECT_THAT(token, EqualsProto(R"pb(pron_parts {
                                        pron: "いんど"
                                        accent { begin_group: true type: 2 }
                                      })pb"));
}

// L1 (low onset with the down-pitch right after the first mora) does not
// exist: a low-onset phrase cannot fall right after its first mora.
TEST(ParsePronWithInlineAccentsTest, KeihanLowOnsetType1IsError) {
  Token token;
  EXPECT_THAT(ParsePronWithInlineAccents("^Lは!し", token.mutable_pron_parts()),
              Not(IsOk()));
}

TEST(ParsePronWithInlineAccentsTest, KeihanLowOnsetWithoutPronIsError) {
  Token token;
  EXPECT_THAT(ParsePronWithInlineAccents("^L", token.mutable_pron_parts()),
              Not(IsOk()));
}

TEST(ParsePronWithInlineAccentsTest, KeihanLowOnsetInLaterPart) {
  Token token;
  ABSL_ASSERT_OK(ParsePronWithInlineAccents("^きょう!^Lと はし",
                                            token.mutable_pron_parts()));
  EXPECT_THAT(token,
              EqualsProto(R"pb(pron_parts {
                                 pron: "きょう"
                                 accent { begin_group: true type: 2 }
                               }
                               pron_parts {
                                 pron: "と"
                                 accent { begin_group: true low_onset: true }
                               }
                               pron_parts { pron: "はし" })pb"));
}

TEST(PopulateFlatAccentsInPronPartsTest, BasicTest) {
  Token token = ParseTextProtoOrDie(
      R"pb(pron_parts {
             pron: "きょう"
             accent { begin_group: true type: 2 }
           }
           pron_parts { pron: "と" }
           pron_parts { pron: "sil" }
      )pb");
  const Token expected = ParseTextProtoOrDie(
      R"pb(pron_parts {
             pron: "きょう"
             accent { begin_group: true type: 2 }
           }
           pron_parts {
             pron: "と"
             accent {}
           }
           pron_parts { pron: "sil" }
      )pb");
  PopulateFlatAccentsInPronParts(token.mutable_pron_parts());
  EXPECT_THAT(token, EqualsProto(expected));
}

TEST(ValidateSingleDownPitchPerAccentPhrase, BasicOk) {
  google::protobuf::RepeatedPtrField<Token::PronPart> parts;
  ABSL_ASSERT_OK(ParsePronWithInlineAccents("^は! は ^は!", &parts));
  ABSL_EXPECT_OK(ValidateSingleDownPitchPerAccentPhrase(parts));
}

TEST(ValidateSingleDownPitchPerAccentPhrase, BasicNotOk) {
  google::protobuf::RepeatedPtrField<Token::PronPart> parts;
  ABSL_ASSERT_OK(ParsePronWithInlineAccents("^は! は は!", &parts));
  EXPECT_THAT(ValidateSingleDownPitchPerAccentPhrase(parts), Not(IsOk()));
}

TEST(ValidateDownPitchMoras, BasicOk) {
  google::protobuf::RepeatedPtrField<Token::PronPart> parts;
  ABSL_ASSERT_OK(ParsePronWithInlineAccents("^あ!", &parts));
  ABSL_EXPECT_OK(ValidateDownPitchMoras(parts));
}

TEST(ValidateDownPitchMoras, BasicNotOk) {
  google::protobuf::RepeatedPtrField<Token::PronPart> parts;
  ABSL_ASSERT_OK(ParsePronWithInlineAccents("^あん!", &parts));
  EXPECT_THAT(ValidateDownPitchMoras(parts), Not(IsOk()));
  EXPECT_THAT(ValidateDownPitchMoras(parts, AccentSystem::kTokyo), Not(IsOk()));
}

// Keihan-type accents may put the down-pitch on ん, ー and っ.
TEST(ValidateDownPitchMoras, KeihanAllowsSpecialMoras) {
  for (const char* pron : {"^いん!ど", "^こー!ひー", "^がっ!こー"}) {
    google::protobuf::RepeatedPtrField<Token::PronPart> parts;
    ABSL_ASSERT_OK(ParsePronWithInlineAccents(pron, &parts));
    EXPECT_THAT(ValidateDownPitchMoras(parts), Not(IsOk())) << pron;
    ABSL_EXPECT_OK(ValidateDownPitchMoras(parts, AccentSystem::kKeihan))
        << pron;
  }
}

}  // namespace
}  // namespace mecari
