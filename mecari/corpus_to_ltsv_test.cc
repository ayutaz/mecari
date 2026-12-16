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

#include "mecari/corpus_to_ltsv.h"

#include <string>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/io.h"
#include "mecari/japanese_mcorpus_format.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::IsOkAndHolds;
using ::testing::HasSubstr;
using ::testing::Not;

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

// Keihan-type register: `^L` on a low-onset phrase start. Continuation parts
// carry the (propagated) register internally but print no marker; the reader
// propagates it again from the phrase start.
TEST(ToStringTest, PronPartsWithLowOnsetAccent) {
  Token token;
  auto& parts = *token.mutable_pron_parts();
  {
    auto* part = parts.Add();
    part->set_pron("そら");
    part->mutable_accent()->set_begin_group(true);
    part->mutable_accent()->set_low_onset(true);
  }
  {
    auto* part = parts.Add();
    part->set_pron("が");
    part->mutable_accent()->set_low_onset(true);
  }
  {
    auto* part = parts.Add();
    part->set_pron("あめ");
    part->mutable_accent()->set_begin_group(true);
    part->mutable_accent()->set_type(2);
    part->mutable_accent()->set_low_onset(true);
  }
  EXPECT_THAT(ToString(parts), IsOkAndHolds("^Lそら >が ^Lあめ!"));
  EXPECT_THAT(ToString(parts, kMCorpusSentenceFlags),
              IsOkAndHolds("^Lそら が ^Lあめ!"));
}

// mcorpus -> LTSV -> mcorpus keeps `^L` and the propagated register.
TEST(ToLTSVTest, KeihanRegisterRoundTripThroughLtsv) {
  constexpr absl::string_view kMcorpus =
      "空(^Lそら)を(お)見る(^Lみる)。{sil-m}\n"
      "猿(^Lさる!)が(が)川(^か!わ)を(お)渡る(^わたる)。{sil-m}\n";
  TrainingCorpus corpus;
  ABSL_ASSERT_OK(ParseMcorpus(kMcorpus, /*add_line_summary=*/false,
                              /*summary_prefix=*/"", &corpus));

  std::string ltsv;
  for (const auto& sentence : corpus.sentences()) {
    for (const auto& token : sentence.tokens()) {
      ABSL_ASSERT_OK(ToLTSV(token, &ltsv, kLTSVCorpusSentenceFlags));
      ltsv += '\n';
    }
    ltsv += '\n';
  }
  EXPECT_THAT(ltsv, HasSubstr("surface:空\tpron:^Lそら\n"));
  EXPECT_THAT(ltsv, HasSubstr("surface:猿\tpron:^Lさる!\n"));

  TrainingCorpus from_ltsv;
  ABSL_ASSERT_OK(io::LoadTrainingCorpusFromLTSVString(ltsv, &from_ltsv));
  ASSERT_EQ(from_ltsv.sentences_size(), 2);
  // を after ^Lそら is low; が after the down-pitch of ^Lさる! is not.
  EXPECT_TRUE(
      from_ltsv.sentences(0).tokens(1).pron_parts(0).accent().low_onset());
  EXPECT_FALSE(
      from_ltsv.sentences(1).tokens(1).pron_parts(0).accent().low_onset());
  EXPECT_THAT(SerializeMcorpus(from_ltsv), IsOkAndHolds(kMcorpus));
}

// Dictionary rows with the Keihan-type lexical accent column round-trip
// byte for byte. The column follows the other columns, as in the data track's
// dictionary, and is written only when there are lexical accents to write.
TEST(ToLTSVTest, KeihanAccentColumnRoundTrip) {
  for (const absl::string_view row : {
           "surface:雨\tpron:あめ_1\tcost:100\tkeihan_accent:L2",
           "surface:あおい\tpron:あおい_0\tkeihan_accent:H0,L0",
           "surface:亜\tpron:あ_1\tpos:名詞,普通名詞,一般,*,*,*\tcost:7422\t"
           "lid:523\trid:6980\tsummary:32973812584817152,119958\t"
           "keihan_accent:H0",
           // Rows without the column are unchanged.
           "surface:亜\tpron:あ\tpos:接頭辞,*,*,*,*,*\tcost:5842\tlid:10120\t"
           "rid:1171\tsummary:18150565487104,66",
       }) {
    ABSL_ASSERT_OK_AND_ASSIGN(const Token token, io::ParseTokenFromLTSV(row));
    EXPECT_THAT(ToLTSV(token, kLTSVDictionaryFlags), IsOkAndHolds(row));
  }

  // Not in corpus sentences (no lexical accents there).
  ABSL_ASSERT_OK_AND_ASSIGN(
      const Token token,
      io::ParseTokenFromLTSV("surface:雨\tpron:あめ_1\tkeihan_accent:L2"));
  EXPECT_THAT(ToLTSV(token, kLTSVCorpusSentenceFlags),
              IsOkAndHolds("surface:雨\tpron:あめ"));
}

// Keihan-type output fields (A6): `low_onset` and `pitch` per pron part, only
// with LTSV_OUTPUT_KEIHAN_FIELDS. Without the flag the output is unchanged,
// whatever the accents are (Tokyo-type output stays byte-identical).
TEST(ToLTSVTest, NoKeihanFieldsWithoutFlag) {
  TrainingCorpus corpus;
  ABSL_ASSERT_OK(
      ParseMcorpus("水(^みず)を(お!)買う(^かう)。{sil-m}\n"
                   "箸(^Lはし)を(お)使う(^つかう)。{sil-m}\n",
                   /*add_line_summary=*/false, /*summary_prefix=*/"", &corpus));
  ASSERT_EQ(corpus.sentences_size(), 2);
  EXPECT_THAT(ToLTSV(corpus.sentences(0), kLTSVCorpusSentenceFlags),
              IsOkAndHolds("surface:水\tpron:^みず\n"
                           "surface:を\tpron:>お!\n"
                           "surface:買う\tpron:^かう\n"
                           "surface:。\tpron:sil-m\n"));
  for (const auto& sentence : corpus.sentences()) {
    ABSL_ASSERT_OK_AND_ASSIGN(const std::string ltsv,
                              ToLTSV(sentence, kLTSVCorpusSentenceFlags));
    EXPECT_THAT(ltsv, Not(HasSubstr("low_onset:")));
    EXPECT_THAT(ltsv, Not(HasSubstr("pitch:")));
    // Token-level output never has them (the pitch needs the whole phrase).
    for (const auto& token : sentence.tokens()) {
      EXPECT_THAT(
          ToLTSV(token, kLTSVCorpusSentenceFlags | LTSV_OUTPUT_KEIHAN_FIELDS),
          IsOkAndHolds(Not(HasSubstr("pitch:"))));
    }
  }
}

TEST(ToLTSVTest, KeihanFields) {
  TrainingCorpus corpus;
  ABSL_ASSERT_OK(
      ParseMcorpus("箸(^Lはし)を(お)使う(^つかう)。{sil-m}\n"
                   "雨(^Lあめ!)が(が)降る(^ふ!る)。{sil-m}\n",
                   /*add_line_summary=*/false, /*summary_prefix=*/"", &corpus));
  ASSERT_EQ(corpus.sentences_size(), 2);
  constexpr int kFlags = kLTSVCorpusSentenceFlags | LTSV_OUTPUT_KEIHAN_FIELDS;
  EXPECT_THAT(
      ToLTSV(corpus.sentences(0), kFlags),
      IsOkAndHolds("surface:箸\tpron:^Lはし\tlow_onset:true\tpitch:LL\n"
                   "surface:を\tpron:>お\tlow_onset:true\tpitch:H\n"
                   "surface:使う\tpron:^つかう\tlow_onset:false\tpitch:HHH\n"
                   "surface:。\tpron:sil-m\n"));
  EXPECT_THAT(
      ToLTSV(corpus.sentences(1), kFlags),
      IsOkAndHolds("surface:雨\tpron:^Lあめ!\tlow_onset:true\tpitch:LH\n"
                   "surface:が\tpron:>が\tlow_onset:true\tpitch:L\n"
                   "surface:降る\tpron:^ふ!る\tlow_onset:false\tpitch:HL\n"
                   "surface:。\tpron:sil-m\n"));
}

// One value per pron part, separated by spaces like `pron`; "-" for a part
// without an accent in a token that has accented parts.
TEST(ToLTSVTest, KeihanFieldsPerPronPart) {
  AnnotatedSentence sentence;
  Token& token = *sentence.add_tokens();
  token.set_surface("雨降り");
  {
    auto* part = token.add_pron_parts();
    part->set_pron("あめ");
    part->mutable_accent()->set_begin_group(true);
  }
  token.add_pron_parts()->set_pron("sil-s");
  {
    auto* part = token.add_pron_parts();
    part->set_pron("ふり");
    part->mutable_accent()->set_begin_group(true);
    part->mutable_accent()->set_low_onset(true);
  }
  EXPECT_THAT(
      ToLTSV(sentence, kLTSVCorpusSentenceFlags | LTSV_OUTPUT_KEIHAN_FIELDS),
      IsOkAndHolds("surface:雨降り\tpron:^あめ sil-s ^Lふり\t"
                   "low_onset:false - true\tpitch:HH - LH\n"));
}

// A low-onset phrase with its nucleus on the first mora has no pattern.
TEST(ToLTSVTest, KeihanFieldsRejectLowOnsetNucleusOnFirstMora) {
  AnnotatedSentence sentence;
  Token& token = *sentence.add_tokens();
  token.set_surface("雨");
  auto* part = token.add_pron_parts();
  part->set_pron("あめ");
  part->mutable_accent()->set_begin_group(true);
  part->mutable_accent()->set_low_onset(true);
  part->mutable_accent()->set_type(1);
  EXPECT_FALSE(
      ToLTSV(sentence, kLTSVCorpusSentenceFlags | LTSV_OUTPUT_KEIHAN_FIELDS)
          .ok());
}

}  // namespace
}  // namespace mecari
