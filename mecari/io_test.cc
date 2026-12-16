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

#include "mecari/io.h"

#include <string>

#include "absl/status/status_matchers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "gloop/util/hash/farmhash.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/filesystem.h"
#include "mecari/pron_type.h"
#include "mecari/testing/parse_text_proto.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

#define EXPECT_NOT_OK(expression) \
  EXPECT_THAT(expression, ::testing::Not(::absl_testing::IsOk()))

namespace mecari {
namespace {

using ::mecari::ParseTextProtoOrDie;
using ::protobuf_matchers::EqualsProto;
using ::protobuf_matchers::proto::IgnoringFields;

std::string GetInlineFilename(absl::string_view text) {
  const std::string filename =
      absl::StrCat(::testing::TempDir(), "/",
                   farmhash::farmhashna::Hash64(text.data(), text.size()));
  filesystem::NewWritableFile(filename)->WriteString(text);
  return filename;
}

}  // namespace

namespace {
Token GetTestToken() {
  Token token;
  token.set_surface("京都");
  auto& pron_part = *token.add_pron_parts();
  pron_part.set_pron("きょうと");
  pron_part.add_lex_accent_type(3);
  pron_part.add_lex_accent_type(0);
  pron_part.mutable_accent()->set_begin_group(true);
  pron_part.mutable_accent()->set_type(2);
  token.set_token_type(Token::COMPOUND);
  token.set_lid(2);
  token.set_rid(3);
  token.set_cost(-10);
  token.set_has_preceding_space(true);
  return token;
}
}  // namespace

TEST(IOTest, FromLTSVTest) {
  const Token token = GetTestToken();
  constexpr char kAccentInlineLTSV[] =
      "surface:京都\tpron:^きょう!と\t"
      "has_preceding_space:true\ttoken_type:COMPOUND\t"
      "cost:-10\tlid:2\trid:3";
  Token t;
  ABSL_EXPECT_OK(io::ParseTokenFromLTSV(kAccentInlineLTSV, &t));
  EXPECT_THAT(token, IgnoringFields({"mecari.Token.PronPart.lex_accent_type"},
                                    protobuf_matchers::EqualsProto(t)));
}

// Dictionary LTSV column `keihan_accent` (Keihan-type lexical accent, Ueno
// notation). The Tokyo-type aType (`_N` in `pron`) is kept as is.
TEST(IOTest, KeihanAccentColumn) {
  ABSL_ASSERT_OK_AND_ASSIGN(
      const Token token,
      io::ParseTokenFromLTSV("surface:雨\tpron:あめ_1\tcost:100\t"
                             "keihan_accent:L2"));
  EXPECT_THAT(token, EqualsProto<Token>(R"pb(
                surface: "雨"
                pron_parts {
                  pron: "あめ"
                  lex_accent_type: 1
                  keihan_lex_accent { type: 2 low_onset: true }
                }
                cost: 100
              )pb"));
  ASSERT_EQ(token.pron_parts(0).keihan_lex_accent_size(), 1);
  EXPECT_TRUE(token.pron_parts(0).keihan_lex_accent(0).low_onset());
  EXPECT_EQ(token.pron_parts(0).keihan_lex_accent(0).type(), 2);

  // Several values, in the order written.
  ABSL_ASSERT_OK_AND_ASSIGN(
      const Token two, io::ParseTokenFromLTSV("surface:あおい\tpron:あおい_0\t"
                                              "keihan_accent:H0,L0"));
  EXPECT_THAT(two.pron_parts(0), EqualsProto<Token::PronPart>(R"pb(
                pron: "あおい"
                lex_accent_type: 0
                keihan_lex_accent { type: 0 low_onset: false }
                keihan_lex_accent { type: 0 low_onset: true }
              )pb"));

  // The column may come before `pron`.
  ABSL_ASSERT_OK_AND_ASSIGN(
      const Token before,
      io::ParseTokenFromLTSV("surface:雨\tkeihan_accent:L2\tpron:あめ_1"));
  EXPECT_THAT(before.pron_parts(0), EqualsProto<Token::PronPart>(R"pb(
                pron: "あめ"
                lex_accent_type: 1
                keihan_lex_accent { type: 2 low_onset: true }
              )pb"));
}

TEST(IOTest, KeihanAccentL1IsError) {
  EXPECT_NOT_OK(
      io::ParseTokenFromLTSV("surface:雨\tpron:あめ_1\tkeihan_accent:L1"));
  EXPECT_NOT_OK(
      io::ParseTokenFromLTSV("surface:雨\tpron:あめ_1\tkeihan_accent:H0,L1"));
}

TEST(IOTest, KeihanAccentMalformedIsError) {
  for (const char* line : {
           "surface:雨\tpron:あめ_1\tkeihan_accent:X2",
           "surface:雨\tpron:あめ_1\tkeihan_accent:2",
           "surface:雨\tpron:あめ_1\tkeihan_accent:H0,",
           // No pron to put the accent on.
           "surface:雨\tkeihan_accent:L2",
       }) {
    EXPECT_NOT_OK(io::ParseTokenFromLTSV(line)) << line;
  }
}

// Rows without the column read as before; `keihan_src` (provenance of
// rule-derived values) is accepted and not kept.
TEST(IOTest, KeihanAccentColumnAbsentOrWithSource) {
  constexpr char kTokyo[] =
      "surface:亜\tpron:あ_1\tpos:名詞,普通名詞,一般,*,*,*\tcost:7422\t"
      "lid:523\trid:6980\tsummary:32973812584817152,119958";
  ABSL_ASSERT_OK_AND_ASSIGN(const Token tokyo, io::ParseTokenFromLTSV(kTokyo));
  EXPECT_THAT(tokyo, EqualsProto<Token>(R"pb(
                surface: "亜"
                pron_parts { pron: "あ" lex_accent_type: 1 }
                pos: "名詞,普通名詞,一般,*,*,*"
                cost: 7422
                lid: 523
                rid: 6980
                summary: "32973812584817152,119958"
              )pb"));

  ABSL_ASSERT_OK_AND_ASSIGN(
      const Token rule, io::ParseTokenFromLTSV(absl::StrCat(
                            kTokyo, "\tkeihan_accent:H0\tkeihan_src:rule")));
  Token expected = tokyo;
  expected.mutable_pron_parts(0)->add_keihan_lex_accent()->set_type(0);
  EXPECT_THAT(rule, EqualsProto(expected));

  // An empty value means none, as an absent column does.
  ABSL_ASSERT_OK_AND_ASSIGN(
      const Token empty,
      io::ParseTokenFromLTSV(absl::StrCat(kTokyo, "\tkeihan_accent:")));
  EXPECT_THAT(empty, EqualsProto(tokyo));
  EXPECT_TRUE(empty.pron_parts(0).keihan_lex_accent().empty());
  ABSL_ASSERT_OK_AND_ASSIGN(const Token empty_with_source,
                            io::ParseTokenFromLTSV(absl::StrCat(
                                kTokyo, "\tkeihan_accent:\tkeihan_src:rule")));
  EXPECT_THAT(empty_with_source, EqualsProto(tokyo));
  // Even without a pron to put it on.
  ABSL_ASSERT_OK_AND_ASSIGN(
      const Token no_pron,
      io::ParseTokenFromLTSV("surface:雨\tkeihan_accent:"));
  EXPECT_THAT(no_pron, EqualsProto<Token>(R"pb(surface: "雨")pb"));
}

TEST(IOTest, KeihanDictionaryFile) {
  constexpr char kSrc[] =
      "surface:ア\tpron:あ_1\tpos:感動詞,一般,*,*,*,*\tcost:7325\tlid:5299\t"
      "rid:2410\tsummary:73021874359116288,265652\tkeihan_accent:H0\t"
      "keihan_src:rule\n"
      "surface:亜\tpron:あ\tpos:接頭辞,*,*,*,*,*\tcost:5842\tlid:10120\t"
      "rid:1171\tsummary:18150565487104,66\n"
      "surface:雨\tpron:あめ_1\tkeihan_accent:L2\n";
  ABSL_ASSERT_OK_AND_ASSIGN(const auto text_dictionary,
                            io::LoadTextDictionaryFromFile(
                                GetInlineFilename(kSrc), PronType::kProns));
  ASSERT_EQ(text_dictionary.entries_size(), 3);
  EXPECT_THAT(text_dictionary.entries(0).pron_parts(0),
              EqualsProto<Token::PronPart>(R"pb(
                pron: "あ"
                lex_accent_type: 1
                keihan_lex_accent { type: 0 }
              )pb"));
  EXPECT_THAT(text_dictionary.entries(1).pron_parts(0),
              EqualsProto<Token::PronPart>(R"pb(pron: "あ")pb"));
  EXPECT_THAT(text_dictionary.entries(2).pron_parts(0),
              EqualsProto<Token::PronPart>(R"pb(
                pron: "あめ"
                lex_accent_type: 1
                keihan_lex_accent { type: 2 low_onset: true }
              )pb"));
}

TEST(IOTest, TrainingCorpusIOTest) {
  TrainingCorpus training_corpus;

  ABSL_EXPECT_OK(
      io::LoadTrainingCorpusFromFile(GetInlineFilename("surface:a\tpron:A\n"
                                                       "surface:b\tpron:B\n\n"
                                                       "surface:x\tpron:X\n"
                                                       "surface:y\tpron:Y\n"),
                                     &training_corpus));

  const TrainingCorpus expected = ParseTextProtoOrDie(R"doc(
   sentences {
      tokens { surface: "a" pron_parts { pron: "A" } }
      tokens { surface: "b" pron_parts { pron: "B" } }
   }
   sentences {
      tokens { surface: "x" pron_parts { pron: "X" } }
      tokens { surface: "y" pron_parts { pron: "Y" } }
   }
)doc");

  EXPECT_THAT(training_corpus, EqualsProto(expected));

  EXPECT_NOT_OK(io::LoadTrainingCorpusFromFile("", &training_corpus));
}

TEST(IOTest, TrainingCorpusEOSIOTest) {
  TrainingCorpus training_corpus;

  ABSL_EXPECT_OK(io::LoadTrainingCorpusFromFile(
      GetInlineFilename("surface:a\tpron:A\n"
                        "surface:x\tpron:X\teos:true\n"
                        "surface:b\tpron:B\teos:true\n"
                        "surface:c\tpron:C\teos:true\n"),
      &training_corpus));

  const TrainingCorpus expected = ParseTextProtoOrDie(R"doc(
   sentences {
      tokens { surface: "a" pron_parts { pron: "A" } }
      tokens { surface: "x" pron_parts { pron: "X" } eos:true }
   }
   sentences {
      tokens { surface: "b" pron_parts { pron: "B" } eos:true }
   }
   sentences {
      tokens { surface: "c" pron_parts { pron: "C" } eos:true }
   }
)doc");

  EXPECT_THAT(training_corpus, EqualsProto(expected));
}

TEST(IOTest, TextDictionaryProtoIOTest) {
  constexpr char kSrc[] =
      "surface:a\tpron:A\treading:R\n"
      "surface:b\tpron:B\n"
      "surface:x\tpron:X\n"
      "surface:y\tpron:Y\n";

  ABSL_ASSERT_OK_AND_ASSIGN(const auto text_dictionary,
                            io::LoadTextDictionaryFromFile(
                                GetInlineFilename(kSrc), PronType::kProns));
  EXPECT_THAT(text_dictionary, EqualsProto<TextDictionary>(R"pb(
                entries {
                  surface: "a"
                  pron_parts { pron: "A" }
                  reading_parts { pron: "R" }
                }
                entries {
                  surface: "b"
                  pron_parts { pron: "B" }
                }
                entries {
                  surface: "x"
                  pron_parts { pron: "X" }
                }
                entries {
                  surface: "y"
                  pron_parts { pron: "Y" }
                }
              )pb"));

  ABSL_ASSERT_OK_AND_ASSIGN(const auto text_dictionary_reading_as_pron,
                            io::LoadTextDictionaryFromFile(
                                GetInlineFilename(kSrc), PronType::kReadings));
  EXPECT_THAT(text_dictionary_reading_as_pron, EqualsProto<TextDictionary>(R"pb(
                entries {
                  surface: "a"
                  pron_parts { pron: "R" }
                }
                entries {
                  surface: "b"
                  pron_parts { pron: "B" }
                }
                entries {
                  surface: "x"
                  pron_parts { pron: "X" }
                }
                entries {
                  surface: "y"
                  pron_parts { pron: "Y" }
                }
              )pb"));
}

}  // namespace mecari
