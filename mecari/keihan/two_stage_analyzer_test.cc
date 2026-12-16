// Copyright 2026 The Mecari Keihan fork contributors.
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

#include "mecari/keihan/two_stage_analyzer.h"

#include <fstream>
#include <string>
#include <vector>

#include "absl/log/check.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/corpus_to_ltsv.h"
#include "mecari/japanese_analyzer_linear.h"
#include "mecari/japanese_analyzer_linear_file_loader.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_mcorpus_format.h"
#include "mecari/japanese_nodes_to_sentence.h"
#include "mecari/keihan/tokyo_to_keihan_converter.h"
#include "mecari/keihan/tokyo_to_keihan_rules.h"
#include "mecari/testing/get_runfiles_dir.h"

namespace mecari {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::StatusIs;
using ::testing::HasSubstr;

using Analyzer = JapaneseAnalyzerLinear<JapaneseLatticeMecari>;

AnnotatedSentence Mcorpus(absl::string_view line) {
  AnnotatedSentence sentence;
  CHECK_OK(ParseMcorpusSentence(line, &sentence)) << line;
  return sentence;
}

std::string ToMcorpus(const AnnotatedSentence& sentence) {
  absl::StatusOr<std::string> line = SerializeMcorpusLine(sentence);
  CHECK_OK(line.status());
  while (!line->empty() && line->back() == '\n') line->pop_back();
  return *line;
}

const Token::PronPart& PartOf(const AnnotatedSentence& sentence, int token,
                              int part = 0) {
  return sentence.tokens(token).pron_parts(part);
}

// --- ConvertTokyoToKeihan (the generated table) ---

// Brief case ③: 2 moras, heiban -> H0.
TEST(ConvertTokyoToKeihanTest, TwoMoraHeibanIsH0) {
  const KeihanLabel label = ConvertTokyoToKeihan(2, 0);
  EXPECT_FALSE(label.low_onset);
  EXPECT_EQ(label.type, 0);
}

TEST(ConvertTokyoToKeihanTest, ThreeMoraRules) {
  const KeihanLabel heiban = ConvertTokyoToKeihan(3, 0);
  EXPECT_TRUE(heiban.low_onset);  // L0
  EXPECT_EQ(heiban.type, 0);
  const KeihanLabel odaka = ConvertTokyoToKeihan(3, 3);
  EXPECT_TRUE(odaka.low_onset);  // L2
  EXPECT_EQ(odaka.type, 2);
}

// The table never gives L1 (which does not exist) nor a nucleus past the
// word, so the converted accents always have a pitch pattern.
TEST(ConvertTokyoToKeihanTest, NoL1AndNucleusWithinWord) {
  for (int m = 1; m <= 8; ++m) {
    for (int t = 0; t <= 3; ++t) {
      const KeihanLabel label = ConvertTokyoToKeihan(m, t);
      EXPECT_FALSE(label.low_onset && label.type == 1) << m << " " << t;
      EXPECT_GE(label.type, 0) << m << " " << t;
      EXPECT_LE(label.type, m) << m << " " << t;
    }
  }
}

TEST(TokyoAccentCategoryTest, NucleusToCategory) {
  EXPECT_EQ(TokyoAccentCategory(3, 0), 0);  // heiban
  EXPECT_EQ(TokyoAccentCategory(3, 1), 1);  // atamadaka
  EXPECT_EQ(TokyoAccentCategory(3, 2), 2);  // nakadaka
  EXPECT_EQ(TokyoAccentCategory(3, 3), 3);  // odaka
  EXPECT_EQ(TokyoAccentCategory(2, 2), 3);  // odaka
  EXPECT_EQ(TokyoAccentCategory(1, 1), 1);  // 1 mora: atamadaka, not odaka
  EXPECT_EQ(TokyoAccentCategory(1, 0), 0);
}

// --- ConvertAccentsTokyoToKeihan ---

std::string Converted(absl::string_view mcorpus) {
  AnnotatedSentence sentence = Mcorpus(mcorpus);
  ConvertAccentsTokyoToKeihan(&sentence);
  return ToMcorpus(sentence);
}

TEST(ConvertAccentsTokyoToKeihanTest, ThreeMoraOdakaBecomesL2) {
  // 3 moras, nucleus 3 (odaka) -> L2; the particle follows the phrase.
  AnnotatedSentence sentence = Mcorpus("男(^おとこ!)が(が)。{sil-m}");
  ConvertAccentsTokyoToKeihan(&sentence);
  EXPECT_EQ(ToMcorpus(sentence), "男(^Lおと!こ)が(が)。{sil-m}");
  EXPECT_TRUE(PartOf(sentence, 0).accent().low_onset());
  // After the nucleus part, the register is false (canonical form).
  EXPECT_FALSE(PartOf(sentence, 1).accent().low_onset());
  EXPECT_FALSE(PartOf(sentence, 2).has_accent());
}

TEST(ConvertAccentsTokyoToKeihanTest, ThreeMoraHeibanBecomesL0) {
  AnnotatedSentence sentence = Mcorpus("侍郎(^じろー)だ(だ)。{sil-m}");
  ConvertAccentsTokyoToKeihan(&sentence);
  EXPECT_EQ(ToMcorpus(sentence), "侍郎(^Lじろー)だ(だ)。{sil-m}");
  // Without a nucleus, the register covers the whole phrase.
  EXPECT_TRUE(PartOf(sentence, 0).accent().low_onset());
  EXPECT_TRUE(PartOf(sentence, 1).accent().low_onset());
}

TEST(ConvertAccentsTokyoToKeihanTest, TwoMoraWords) {
  EXPECT_EQ(Converted("箸(^は!し)を(お)"), "箸(^は!し)を(お)");  // H1
  EXPECT_EQ(Converted("橋(^はし!)を(お)"), "橋(^は!し)を(お)");  // odaka: H1
  EXPECT_EQ(Converted("飴(^あめ)が(が)"), "飴(^あめ)が(が)");    // H0
}

// The word is the phrase-head token only. A nucleus on a later part (ます,
// です, ...) is not the word's: the word is looked up as heiban, and when its
// label has no nucleus, the later nucleus is kept where it is.
TEST(ConvertAccentsTokyoToKeihanTest, LaterNucleusIsKeptOnHeibanWord) {
  // あり: 2 moras, heiban -> H0; the nucleus of ます stays on ま.
  AnnotatedSentence ari = Mcorpus("あり(^あり)ます(ま!す)。{sil-m}");
  ConvertAccentsTokyoToKeihan(&ari);
  EXPECT_EQ(ToMcorpus(ari), "あり(^あり)ます(ま!す)。{sil-m}");
  EXPECT_FALSE(PartOf(ari, 0).accent().low_onset());
  EXPECT_FALSE(PartOf(ari, 1).accent().low_onset());
  // はじめ: 3 moras, heiban -> L0; the nucleus on ま (mora 4 of the phrase)
  // keeps the phrase low-onset up to it.
  AnnotatedSentence hajime = Mcorpus("始め(^はじめ)ます(ま!す)");
  ConvertAccentsTokyoToKeihan(&hajime);
  EXPECT_EQ(ToMcorpus(hajime), "始め(^Lはじめ)ます(ま!す)");
  EXPECT_TRUE(PartOf(hajime, 0).accent().low_onset());
  EXPECT_TRUE(PartOf(hajime, 1).accent().low_onset());
  // お (1 mora, heiban -> H0) + 菓子: the nucleus stays on し.
  AnnotatedSentence okashi = Mcorpus("お(^お)菓子(かし!)を(お)");
  ConvertAccentsTokyoToKeihan(&okashi);
  EXPECT_EQ(ToMcorpus(okashi), "お(^お)菓子(かし!)を(お)");
  EXPECT_FALSE(PartOf(okashi, 1).accent().low_onset());
  // 代表 (4 moras, heiban -> H0) + 候補: the nucleus stays on こ.
  EXPECT_EQ(Converted("代表(^だいひょー)候補(こ!ーほ)"),
            "代表(^だいひょー)候補(こ!ーほ)");
}

// When the word's label has a nucleus, it wins and later nuclei are dropped.
TEST(ConvertAccentsTokyoToKeihanTest, WordNucleusWinsOverLaterNucleus) {
  // 箸: 2 moras, atamadaka -> H1.
  EXPECT_EQ(Converted("箸(^は!し)です(で!す)"), "箸(^は!し)です(です)");
  // 男: 3 moras, odaka -> L2.
  AnnotatedSentence otoko = Mcorpus("男(^おとこ!)です(で!す)");
  ConvertAccentsTokyoToKeihan(&otoko);
  EXPECT_EQ(ToMcorpus(otoko), "男(^Lおと!こ)です(です)");
  EXPECT_TRUE(PartOf(otoko, 0).accent().low_onset());
  EXPECT_FALSE(PartOf(otoko, 1).accent().low_onset());
}

// A word whose label has no nucleus takes a later nucleus even if the word
// had a Tokyo-type one (桜: 3 moras, nakadaka -> H0).
TEST(ConvertAccentsTokyoToKeihanTest, LaterNucleusAfterWordWithoutKeihanOne) {
  EXPECT_EQ(Converted("桜(^さく!ら)です(で!す)"), "桜(^さくら)です(で!す)");
  EXPECT_EQ(Converted("桜(^さく!ら)が(が)"), "桜(^さくら)が(が)");
}

// The word is all the pron parts of the head token (within the phrase).
TEST(ConvertAccentsTokyoToKeihanTest, WordIsAllPartsOfTheHeadToken) {
  // とーきょー + と = 5 moras, nucleus 5 (odaka) -> H0 (4+ moras).
  EXPECT_EQ(Converted("東京都(^とーきょー と!)に(に)"),
            "東京都(^とーきょー と)に(に)");
  // 3 moras in 2 parts, odaka -> L2: the nucleus on the first part's last
  // mora.
  EXPECT_EQ(Converted("男子(^おと こ!)が(が)"), "男子(^Lおと! こ)が(が)");
}

// Phrases are converted one by one; pauses keep no accent.
TEST(ConvertAccentsTokyoToKeihanTest, SeveralPhrasesAndPauses) {
  EXPECT_EQ(Converted("雨(^あ!め)、{sil-m}侍郎(^じろー)だ(だ)。{sil-m}"),
            "雨(^あ!め)、{sil-m}侍郎(^Lじろー)だ(だ)。{sil-m}");
}

// A phrase start inside a multi-part token.
TEST(ConvertAccentsTokyoToKeihanTest, PhraseStartsInsideAToken) {
  // じゅー (2 moras, heiban) -> H0; ご (1 mora, nucleus 1) -> H0.
  EXPECT_EQ(Converted("15(^じゅー ^ご!)日(にち)"), "15(^じゅー ^ご)日(にち)");
}

// --- ConvertAccentsTokyoToKeihanLearned (converter mode, E2c) ---

std::string ConvertedLearned(absl::string_view mcorpus) {
  AnnotatedSentence sentence = Mcorpus(mcorpus);
  ConvertAccentsTokyoToKeihanLearned(&sentence);
  return ToMcorpus(sentence);
}

KeihanLabel Learned(absl::string_view surface, absl::string_view reading,
                    int nucleus) {
  return ConvertTokyoToKeihanLearned(
      {surface, reading, KeihanMoraCount(reading), nucleus});
}

// `mcorpus` with the register `low_onset` on its phrase head ("^" -> "^L"
// when true).
std::string WithRegister(std::string mcorpus, bool low_onset) {
  if (low_onset) mcorpus.replace(mcorpus.find("(^") + 2, 0, "L");
  return mcorpus;
}

// Golden parity with Python (`keihan_tools.converter_cpp.cpp_label_sentence`,
// the same procedure as the silver labeler's converter mode without a
// lexicon) on stage 1's output for the 100 evaluation sentences.
TEST(ConvertAccentsTokyoToKeihanLearnedTest, MatchesPythonOnGoldenSentences) {
  std::ifstream in(testing::GetDataDependencyFilepath(
      "mecari/mecari/keihan/testdata/converter_golden_sentences.tsv"));
  ASSERT_TRUE(in.good());
  std::string line;
  int rows = 0;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    const std::vector<std::string> c = absl::StrSplit(line, '\t');
    ASSERT_EQ(c.size(), 3u) << line;
    EXPECT_EQ(ConvertedLearned(c[1]), c[2]) << c[0];
    ++rows;
  }
  EXPECT_EQ(rows, 100);
}

// The converter is applied to the content word: from the phrase head up to
// the first function token (が).
TEST(ConvertAccentsTokyoToKeihanLearnedTest, ContentWordEndsBeforeParticle) {
  const KeihanLabel hashi = Learned("橋", "はし", 2);
  const std::string expected = hashi.type == 1   ? "橋(^は!し)が(が)"
                               : hashi.type == 2 ? "橋(^はし!)が(が)"
                                                 : "橋(^はし)が(が)";
  EXPECT_EQ(ConvertedLearned("橋(^はし!)が(が)"),
            WithRegister(expected, hashi.low_onset));
}

// A Tokyo-type nucleus after the content word (on まし) keeps its position;
// only the register comes from the content word (E2b fix 1).
TEST(ConvertAccentsTokyoToKeihanLearnedTest, LaterTokyoNucleusKeepsPosition) {
  const KeihanLabel kaki = Learned("書き", "かき", 0);
  AnnotatedSentence sentence = Mcorpus("書き(^かき)まし(ま!し)た(た)");
  ConvertAccentsTokyoToKeihanLearned(&sentence);
  EXPECT_EQ(ToMcorpus(sentence),
            WithRegister("書き(^かき)まし(ま!し)た(た)", kaki.low_onset));
  EXPECT_EQ(PartOf(sentence, 0).accent().low_onset(), kaki.low_onset);
  EXPECT_EQ(PartOf(sentence, 1).accent().low_onset(), kaki.low_onset);
  EXPECT_FALSE(PartOf(sentence, 2).accent().low_onset());
}

// A compound content word (駐輪 + 場): the nucleus from the whole word, the
// register from its front part (register preservation), unless that is L1.
TEST(ConvertAccentsTokyoToKeihanLearnedTest, RegisterFromFrontOfCompound) {
  const KeihanLabel whole = Learned("駐輪場", "ちゅーりんじょー", 0);
  const KeihanLabel front = Learned("駐輪", "ちゅーりん", 0);
  KeihanLabel label{front.low_onset, whole.type};
  if (label.low_onset && label.type == 1) label = whole;
  AnnotatedSentence sentence = Mcorpus("駐輪(^ちゅーりん)場(じょー)で(で)");
  ConvertAccentsTokyoToKeihanLearned(&sentence);
  EXPECT_EQ(PartOf(sentence, 0).accent().low_onset(), label.low_onset);
  int nucleus = 0;
  int moras = 0;
  for (int t = 0; t < 2; ++t) {
    const Token::PronPart& part = PartOf(sentence, t);
    if (part.accent().type() > 0 && nucleus == 0) {
      nucleus = moras + static_cast<int>(part.accent().type());
    }
    moras += KeihanMoraCount(part.pron());
  }
  EXPECT_EQ(nucleus, label.type);
  EXPECT_EQ(PartOf(sentence, 2).accent().type(), 0);  // never on で
}

// The function-word surfaces decide where the content word ends: し (mostly
// する) is part of it, て is not.
TEST(ConvertAccentsTokyoToKeihanLearnedTest, SuruIsPartOfTheContentWord) {
  const KeihanLabel whole = Learned("勉強し", "べんきょーし", 0);
  const KeihanLabel front = Learned("勉強", "べんきょー", 0);
  KeihanLabel label{front.low_onset, whole.type};
  if (label.low_onset && label.type == 1) label = whole;
  AnnotatedSentence sentence = Mcorpus("勉強(^べんきょー)し(し)て(て)");
  ConvertAccentsTokyoToKeihanLearned(&sentence);
  EXPECT_EQ(PartOf(sentence, 0).accent().low_onset(), label.low_onset);
  EXPECT_EQ(PartOf(sentence, 2).accent().type(), 0);
}

// The output always has a Keihan-type pitch pattern (no L1), and phrase
// boundaries and pauses are kept.
TEST(ConvertAccentsTokyoToKeihanLearnedTest, NoL1AndPhrasesKept) {
  for (const char* line :
       {"男(^おとこ!)が(が)。{sil-m}",
        "雨(^あ!め)、{sil-m}侍郎(^じろー)だ(だ)。{sil-m}",
        "15(^じゅー ^ご!)日(にち)", "駐輪(^ちゅ!ーりん)場(じょー)",
        "東京都(^とーきょー と!)に(に)"}) {
    AnnotatedSentence sentence = Mcorpus(line);
    const AnnotatedSentence before = sentence;
    ConvertAccentsTokyoToKeihanLearned(&sentence);
    EXPECT_THAT(CheckSameSegmentationAndProns(sentence, before), IsOk());
    for (int t = 0; t < sentence.tokens_size(); ++t) {
      for (int p = 0; p < sentence.tokens(t).pron_parts_size(); ++p) {
        EXPECT_EQ(PartOf(sentence, t, p).accent().begin_group(),
                  PartOf(before, t, p).accent().begin_group())
            << line;
        const auto& accent = PartOf(sentence, t, p).accent();
        EXPECT_FALSE(accent.begin_group() && accent.low_onset() &&
                     accent.type() == 1)
            << line;
      }
    }
    EXPECT_THAT(
        ToLTSV(sentence, kLTSVCorpusSentenceFlags | LTSV_OUTPUT_KEIHAN_FIELDS)
            .status(),
        IsOk())
        << line;
  }
}

// A silence unit (sil-s, no accent) is not part of the phrase: it adds no
// mora and never takes the nucleus (Python: same output; E2c fix 1, jsut5000
// sentence 2258).
TEST(ConvertAccentsTokyoToKeihanLearnedTest, SilenceUnitIsNotInThePhrase) {
  EXPECT_EQ(ConvertedLearned("836(^はち さ!ん ^ろく!)-(の sil-s)"),
            "836(^はち さ!ん ^ろく)-(の sil-s)");
}

// A function token followed by a silence unit is still wholly in the phrase
// (all its accented parts are), so it ends the content word: 男 alone, not
// 男が (Python gives the same output).
TEST(ConvertAccentsTokyoToKeihanLearnedTest,
     FunctionTokenWithSilenceEndsContentWord) {
  EXPECT_EQ(ConvertedLearned("男(^おとこ!)が(が)"), "男(^お!とこ)が(が)");
  EXPECT_EQ(ConvertedLearned("男(^おとこ!)が(が sil-s)"),
            "男(^お!とこ)が(が sil-s)");
}

// A Tokyo-type nucleus after the content word keeps its position with the
// content word's register, but never as L1 (a zero-mora content word).
TEST(KeepTokyoNucleusAfterContentWordTest, NeverL1) {
  const auto keep = [](KeihanLabel content, int nucleus) {
    const KeihanLabel l = KeepTokyoNucleusAfterContentWord(content, nucleus);
    return std::make_pair(l.low_onset, l.type);
  };
  EXPECT_EQ(keep({.low_onset = true, .type = 0}, 1), std::make_pair(false, 1));
  EXPECT_EQ(keep({.low_onset = true, .type = 0}, 3), std::make_pair(true, 3));
  EXPECT_EQ(keep({.low_onset = false, .type = 2}, 1), std::make_pair(false, 1));
}

// --- ResetInvalidKeihanPhrases (M6) ---

// `mcorpus` with the nucleus of the pron part `part` of token `token` set to
// mora 1 (as an L1 phrase: the parser cannot write one).
AnnotatedSentence WithNucleusOne(absl::string_view mcorpus, int token,
                                 int part = 0) {
  AnnotatedSentence sentence = Mcorpus(mcorpus);
  sentence.mutable_tokens(token)
      ->mutable_pron_parts(part)
      ->mutable_accent()
      ->set_type(1);
  return sentence;
}

// Only a phrase without a Keihan-type pitch pattern (L1) becomes H0; the
// other phrases, the phrase boundaries and the prons are kept.
TEST(ResetInvalidKeihanPhrasesTest, OnlyPhrasesWithoutAPatternBecomeH0) {
  AnnotatedSentence sentence =
      WithNucleusOne("雨(^Lあめ!)が(が)、{sil-m}箸(^Lはし)を(お)", 3);
  const AnnotatedSentence before = sentence;
  EXPECT_EQ(ResetInvalidKeihanPhrases(&sentence), 1);
  EXPECT_EQ(ToMcorpus(sentence), "雨(^Lあめ!)が(が)、{sil-m}箸(^はし)を(お)");
  EXPECT_THAT(CheckSameSegmentationAndProns(sentence, before), IsOk());
  EXPECT_THAT(
      ToLTSV(sentence, kLTSVCorpusSentenceFlags | LTSV_OUTPUT_KEIHAN_FIELDS)
          .status(),
      IsOk());
  // Already valid: nothing changes.
  EXPECT_EQ(ResetInvalidKeihanPhrases(&sentence), 0);
  EXPECT_EQ(ToMcorpus(sentence), "雨(^Lあめ!)が(が)、{sil-m}箸(^はし)を(お)");
}

// The nucleus on a later part of the phrase counts from the phrase start, as
// `KeihanPhrasePitches` does: L1 only when it lands on the first mora.
TEST(ResetInvalidKeihanPhrasesTest, NucleusCountsFromThePhraseStart) {
  AnnotatedSentence later = WithNucleusOne("箸(^Lはし)を(お)", 1);  // L3
  EXPECT_EQ(ResetInvalidKeihanPhrases(&later), 0);
  EXPECT_EQ(ToMcorpus(later), "箸(^Lはし)を(お!)");
  // A zero-mora part before the nucleus part (a non-kana pron) adds no mora.
  AnnotatedSentence zero = WithNucleusOne("・雨(^L・ あめ)", 0, 1);
  EXPECT_EQ(ResetInvalidKeihanPhrases(&zero), 1);
  EXPECT_EQ(ToMcorpus(zero), "・雨(^・ あめ)");
}

// A nucleus beyond the moras of its part (here on a zero-mora, non-kana part)
// cannot be written either: the phrase becomes H0.
TEST(ResetInvalidKeihanPhrasesTest, NucleusBeyondItsPartBecomesH0) {
  AnnotatedSentence sentence = WithNucleusOne("・(^・)糸(いと)が(が)", 0);
  EXPECT_EQ(ResetInvalidKeihanPhrases(&sentence), 1);
  EXPECT_EQ(ToMcorpus(sentence), "・(^・)糸(いと)が(が)");
  AnnotatedSentence high = Mcorpus("糸(^いと)が(が)");
  high.mutable_tokens(0)->mutable_pron_parts(0)->mutable_accent()->set_type(3);
  EXPECT_EQ(ResetInvalidKeihanPhrases(&high), 1);
  EXPECT_EQ(ToMcorpus(high), "糸(^いと)が(が)");
}

// After conversion every phrase has a Keihan-type pitch pattern, so the LTSV
// output with the Keihan fields can be written (`mecari_analyze_main` stops
// the whole batch otherwise), also when the converter's mora count
// (`KeihanMoraCount`) and `LengthInMora` disagree: non-kana or isolated small
// kana in a pron.
TEST(ConvertAccentsToKeihanTest, EveryPhraseHasAPitchPattern) {
  for (const char* line :
       {// The converter puts the nucleus on the non-kana part (one mora for
       // `KeihanMoraCount`, none for `LengthInMora`).
       "・(^・)糸(いと!)", "〇(^〇)糸(いと!)", "々(^々)糸(いと!)",
       "a(^a)糸(いと!)", "x(^x)糸(いと!)", "・・(^・・)心(こころ!)",
       "・(^・)糸(いと!)が(が)",
       // Other non-kana and isolated small kana.
       "・雨(^・あ!め)", "〇雨(^〇あ!め)", "々音(^々おと!)", "a雨(^aあ!め)",
       "・足(^・あし!)が(が)", "・(^・)雨(あ!め)", "x(^x)秋(あ!き)が(が)",
       "ぃぇー(^ぃぇー!)", "ぃぇー(^ぃ!ぇー)が(が)", "ぁ雨(^ぁあ!め)",
       "ぃぇー(^ぃぇー)", "ゃ(^ゃ!)"}) {
    for (const KeihanConversion conversion :
         {KeihanConversion::kLearnedConverter, KeihanConversion::kRules}) {
      AnnotatedSentence sentence = Mcorpus(line);
      const AnnotatedSentence before = sentence;
      ConvertAccentsToKeihan(&sentence, conversion);
      EXPECT_THAT(CheckSameSegmentationAndProns(sentence, before), IsOk());
      EXPECT_THAT(ToLTSV(sentence,
                         kLTSVCorpusSentenceFlags | LTSV_OUTPUT_KEIHAN_FIELDS)
                      .status(),
                  IsOk())
          << line;
      EXPECT_THAT(SerializeMcorpusLine(sentence).status(), IsOk()) << line;
    }
  }
}

// ConvertAccentsToKeihan picks the conversion.
TEST(ConvertAccentsToKeihanTest, LearnedOrRules) {
  AnnotatedSentence learned = Mcorpus("男(^おとこ!)が(が)");
  ConvertAccentsToKeihan(&learned, KeihanConversion::kLearnedConverter);
  EXPECT_EQ(ToMcorpus(learned), ConvertedLearned("男(^おとこ!)が(が)"));
  AnnotatedSentence rules = Mcorpus("男(^おとこ!)が(が)");
  ConvertAccentsToKeihan(&rules, KeihanConversion::kRules);
  EXPECT_EQ(ToMcorpus(rules), Converted("男(^おとこ!)が(が)"));
}

// --- CheckSameSegmentationAndProns ---

TEST(CheckSameSegmentationAndPronsTest, AccentsAreIgnored) {
  EXPECT_THAT(
      CheckSameSegmentationAndProns(Mcorpus("雨(^あ!め)が(が)。{sil-m}"),
                                    Mcorpus("雨(^Lあめ!)が(が)。{sil-m}")),
      IsOk());
}

TEST(CheckSameSegmentationAndPronsTest, DifferentPron) {
  EXPECT_THAT(
      CheckSameSegmentationAndProns(Mcorpus("侍郎(^じろー)だ(だ)"),
                                    Mcorpus("侍郎(^じろう)だ(だ)")),
      StatusIs(absl::StatusCode::kFailedPrecondition, HasSubstr("じろう")));
}

TEST(CheckSameSegmentationAndPronsTest, DifferentSegmentation) {
  EXPECT_THAT(CheckSameSegmentationAndProns(Mcorpus("侍郎(^じろー)だ(だ)"),
                                            Mcorpus("侍(^じ)郎(ろー)だ(だ)")),
              StatusIs(absl::StatusCode::kFailedPrecondition));
  EXPECT_THAT(CheckSameSegmentationAndProns(Mcorpus("侍郎(^じろー)だ(だ)"),
                                            AnnotatedSentence()),
              StatusIs(absl::StatusCode::kFailedPrecondition));
  EXPECT_THAT(CheckSameSegmentationAndProns(Mcorpus("15(^じゅー ^ご!)"),
                                            Mcorpus("15(^じゅーご)")),
              StatusIs(absl::StatusCode::kFailedPrecondition));
}

// --- MakeStage2Input ---

TEST(MakeStage2InputTest, KeepsTokensAndRemovesAccents) {
  const AnnotatedSentence stage1 =
      Mcorpus("雨(^あ!め)が(が)降る(^ふ!る)。{sil-m}");
  ABSL_ASSERT_OK_AND_ASSIGN(const AnnotatedSentence input,
                            MakeStage2Input(stage1, /*normalize=*/true));
  EXPECT_THAT(CheckSameSegmentationAndProns(stage1, input), IsOk());
  for (const Token& token : input.tokens()) {
    for (const Token::PronPart& part : token.pron_parts()) {
      EXPECT_FALSE(part.accent().begin_group()) << token.surface();
      EXPECT_EQ(part.accent().type(), 0) << token.surface();
    }
  }
}

// Surfaces are normalized only when the input text was (--normalize_input).
TEST(MakeStage2InputTest, NormalizesSurfacesOnlyWhenAsked) {
  const AnnotatedSentence stage1 = Mcorpus("ｱﾒ(^あめ)");
  ABSL_ASSERT_OK_AND_ASSIGN(const AnnotatedSentence normalized,
                            MakeStage2Input(stage1, /*normalize=*/true));
  EXPECT_EQ(normalized.tokens(0).surface(), "アメ");
  ABSL_ASSERT_OK_AND_ASSIGN(const AnnotatedSentence kept,
                            MakeStage2Input(stage1, /*normalize=*/false));
  EXPECT_EQ(kept.tokens(0).surface(), "ｱﾒ");
}

// --- MergeTwoStage ---

TEST(MergeTwoStageTest, SameProns_TakesStage2Accents) {
  const AnnotatedSentence stage1 = Mcorpus("雨(^あ!め)が(が)。{sil-m}");
  const TwoStageResult result =
      MergeTwoStage(stage1, Mcorpus("雨(^Lあめ!)が(が)。{sil-m}"));
  EXPECT_FALSE(result.fell_back);
  EXPECT_EQ(result.fallback_reason, "");
  EXPECT_EQ(ToMcorpus(result.sentence), "雨(^Lあめ!)が(が)。{sil-m}");
}

// The fallback is the learned converter by default.
TEST(MergeTwoStageTest, Stage2Error_FallsBack) {
  const TwoStageResult result = MergeTwoStage(Mcorpus("侍郎(^じろー)だ(だ)"),
                                              absl::InternalError("boom"));
  EXPECT_TRUE(result.fell_back);
  EXPECT_THAT(result.fallback_reason, HasSubstr("boom"));
  EXPECT_EQ(ToMcorpus(result.sentence),
            ConvertedLearned("侍郎(^じろー)だ(だ)"));
}

// The B2 rule table as the fallback, for comparison.
TEST(MergeTwoStageTest, Stage2Error_FallsBackToRulesWhenAsked) {
  const TwoStageResult result =
      MergeTwoStage(Mcorpus("侍郎(^じろー)だ(だ)"), absl::InternalError("boom"),
                    KeihanConversion::kRules);
  EXPECT_TRUE(result.fell_back);
  EXPECT_EQ(ToMcorpus(result.sentence), "侍郎(^Lじろー)だ(だ)");
}

// The spike's "missing_candidate": stage 2 silently returned nothing.
TEST(MergeTwoStageTest, EmptyStage2_FallsBack) {
  const TwoStageResult result =
      MergeTwoStage(Mcorpus("侍郎(^じろー)だ(だ)"), AnnotatedSentence());
  EXPECT_TRUE(result.fell_back);
  EXPECT_EQ(ToMcorpus(result.sentence),
            ConvertedLearned("侍郎(^じろー)だ(だ)"));
}

TEST(MergeTwoStageTest, DifferentPron_FallsBackToStage1Prons) {
  const TwoStageResult result = MergeTwoStage(Mcorpus("侍郎(^じろー)だ(だ)"),
                                              Mcorpus("侍郎(^Lじろう)だ(だ)"));
  EXPECT_TRUE(result.fell_back);
  EXPECT_THAT(result.fallback_reason, HasSubstr("じろう"));
  EXPECT_EQ(ToMcorpus(result.sentence),
            ConvertedLearned("侍郎(^じろー)だ(だ)"));
}

// Stage 2 accents without a Keihan-type pitch pattern (L1) are not output.
TEST(MergeTwoStageTest, Stage2L1_FallsBack) {
  AnnotatedSentence stage2 = Mcorpus("箸(^Lはし)を(お)");
  stage2.mutable_tokens(0)->mutable_pron_parts(0)->mutable_accent()->set_type(
      1);
  const TwoStageResult result =
      MergeTwoStage(Mcorpus("箸(^は!し)を(お)"), stage2);
  EXPECT_TRUE(result.fell_back);
  EXPECT_EQ(ToMcorpus(result.sentence), ConvertedLearned("箸(^は!し)を(お)"));
}

// --- AnalyzeTwoStage with the tiny models of mecari/keihan/testdata ---

const Analyzer& TokyoModel() {
  static const auto* const kAnalyzer = new Analyzer(
      LoadJapaneseAnalyzerLinear(testing::GetDataDependencyFilepath(
          "mecari/mecari/keihan/testdata/tokyo.model")));
  return *kAnalyzer;
}

const Analyzer& KeihanModel() {
  static const auto* const kAnalyzer = new Analyzer(
      LoadJapaneseAnalyzerLinear(testing::GetDataDependencyFilepath(
          "mecari/mecari/keihan/testdata/keihan.model")));
  return *kAnalyzer;
}

// Stage 1 alone (as `mecari_analyze_main` with the Tokyo-type model).
AnnotatedSentence Stage1Alone(absl::string_view text) {
  JapaneseLatticeMecari lattice;
  const auto nodes =
      TokyoModel().Analyze(text, &lattice, /*diagnostics=*/nullptr);
  CHECK_OK(nodes.status());
  CHECK_OK(TokyoModel().PredictAccents(&lattice, *nodes, nullptr));
  AnnotatedSentence sentence;
  CHECK_OK(PopulateAnalyzerResult(lattice.text(), *nodes, &sentence));
  return sentence;
}

// The A6 output fields (low_onset, pitch) can be written for `sentence`.
void ExpectKeihanFieldsWritable(const AnnotatedSentence& sentence) {
  const absl::StatusOr<std::string> ltsv =
      ToLTSV(sentence, kLTSVCorpusSentenceFlags | LTSV_OUTPUT_KEIHAN_FIELDS);
  ASSERT_THAT(ltsv.status(), IsOk());
  EXPECT_THAT(*ltsv, HasSubstr("\tpitch:"));
}

// Brief case ①: a normal sentence has stage 1's tokens and pronunciations,
// with stage 2's (Keihan-type) accents.
TEST(AnalyzeTwoStageTest, NormalSentence) {
  const AnnotatedSentence stage1 = Stage1Alone("雨が降る。");
  ASSERT_EQ(ToMcorpus(stage1), "雨(^あ!め)が(が)降る(^ふ!る)。{sil-m}");
  ABSL_ASSERT_OK_AND_ASSIGN(
      const TwoStageResult result,
      AnalyzeTwoStage(TokyoModel(), KeihanModel(), "雨が降る。"));
  EXPECT_FALSE(result.fell_back) << result.fallback_reason;
  EXPECT_THAT(CheckSameSegmentationAndProns(result.sentence, stage1), IsOk());
  // Stage 2's register: low onset (impossible for the Tokyo-type model).
  EXPECT_TRUE(PartOf(result.sentence, 0).accent().begin_group());
  EXPECT_TRUE(PartOf(result.sentence, 0).accent().low_onset());
  ExpectKeihanFieldsWritable(result.sentence);
}

// Brief case ②: stage 2's dictionary has 侍郎 only as じろう, so stage 2 gives
// another pronunciation. The output keeps stage 1's じろー and converts its
// Tokyo-type accent (3 moras, heiban) with the learned converter.
TEST(AnalyzeTwoStageTest, Stage2PronDiffers_FallsBack) {
  const AnnotatedSentence stage1 = Stage1Alone("侍郎だ。");
  ASSERT_EQ(ToMcorpus(stage1), "侍郎(^じろー)だ(だ)。{sil-m}");
  ABSL_ASSERT_OK_AND_ASSIGN(
      const TwoStageResult result,
      AnalyzeTwoStage(TokyoModel(), KeihanModel(), "侍郎だ。"));
  EXPECT_TRUE(result.fell_back);
  EXPECT_THAT(result.fallback_reason, HasSubstr("じろう"));
  EXPECT_THAT(CheckSameSegmentationAndProns(result.sentence, stage1), IsOk());
  const KeihanLabel expected = Learned("侍郎", "じろー", 0);
  const Token::PronPart& jiro = PartOf(result.sentence, 0);
  EXPECT_EQ(jiro.pron(), "じろー");
  EXPECT_TRUE(jiro.accent().begin_group());
  EXPECT_EQ(jiro.accent().low_onset(), expected.low_onset);
  EXPECT_EQ(static_cast<int>(jiro.accent().type()), expected.type);
  EXPECT_EQ(ToMcorpus(result.sentence),
            ConvertedLearned("侍郎(^じろー)だ(だ)。{sil-m}"));
  ExpectKeihanFieldsWritable(result.sentence);
}

// The B2 rule table as the fallback (TwoStageOptions::fallback): L0.
TEST(AnalyzeTwoStageTest, Stage2PronDiffers_FallsBackToRulesWhenAsked) {
  ABSL_ASSERT_OK_AND_ASSIGN(
      const TwoStageResult result,
      AnalyzeTwoStage(TokyoModel(), KeihanModel(), "侍郎だ。",
                      TwoStageOptions{.fallback = KeihanConversion::kRules}));
  EXPECT_TRUE(result.fell_back);
  EXPECT_EQ(ToMcorpus(result.sentence), "侍郎(^Lじろー)だ(だ)。{sil-m}");
}

// --- AnalyzeConverted: stage 1 only, then a conversion (converter / rules) ---

TEST(AnalyzeConvertedTest, ConverterModeIsStage1WithLearnedAccents) {
  const AnnotatedSentence stage1 = Stage1Alone("侍郎だ。");
  ABSL_ASSERT_OK_AND_ASSIGN(
      const AnnotatedSentence converted,
      AnalyzeConverted(TokyoModel(), "侍郎だ。",
                       KeihanConversion::kLearnedConverter));
  EXPECT_THAT(CheckSameSegmentationAndProns(converted, stage1), IsOk());
  EXPECT_EQ(ToMcorpus(converted), ConvertedLearned(ToMcorpus(stage1)));
  ExpectKeihanFieldsWritable(converted);
}

TEST(AnalyzeConvertedTest, RulesModeIsStage1WithRuleAccents) {
  ABSL_ASSERT_OK_AND_ASSIGN(
      const AnnotatedSentence converted,
      AnalyzeConverted(TokyoModel(), "侍郎だ。", KeihanConversion::kRules));
  EXPECT_EQ(ToMcorpus(converted), "侍郎(^Lじろー)だ(だ)。{sil-m}");
}

TEST(AnalyzeConvertedTest, WithoutNormalization) {
  ABSL_ASSERT_OK_AND_ASSIGN(
      const AnnotatedSentence converted,
      AnalyzeConverted(TokyoModel(), "ｱﾒが降る。",
                       KeihanConversion::kLearnedConverter,
                       TwoStageOptions{.normalize_input = false}));
  EXPECT_EQ(converted.tokens(0).surface(), "ｱ");
}

TEST(AnalyzeConvertedTest, RejectsAKeihanTypeModel) {
  EXPECT_THAT(
      AnalyzeConverted(KeihanModel(), "雨が降る。",
                       KeihanConversion::kLearnedConverter),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("Tokyo-type")));
}

// With normalize_input=false, text that normalization would change is not
// normalized for stage 2 either, so it does not fall back for that.
TEST(AnalyzeTwoStageTest, WithoutNormalization) {
  ABSL_ASSERT_OK_AND_ASSIGN(
      const TwoStageResult result,
      AnalyzeTwoStage(TokyoModel(), KeihanModel(), "ｱﾒが降る。",
                      TwoStageOptions{.normalize_input = false}));
  EXPECT_FALSE(result.fell_back) << result.fallback_reason;
  // Stage 1 splits the unknown ｱﾒ; its surface stays unnormalized.
  EXPECT_EQ(result.sentence.tokens(0).surface(), "ｱ");
}

TEST(AnalyzeTwoStageTest, RejectsModelsOfTheWrongAccentSystem) {
  EXPECT_THAT(
      AnalyzeTwoStage(KeihanModel(), KeihanModel(), "雨が降る。"),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("stage 1")));
  EXPECT_THAT(
      AnalyzeTwoStage(TokyoModel(), TokyoModel(), "雨が降る。"),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("stage 2")));
}

}  // namespace
}  // namespace mecari
