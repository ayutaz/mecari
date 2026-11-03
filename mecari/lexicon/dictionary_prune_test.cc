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

#include "mecari/lexicon/dictionary_prune.h"

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/special_prons.h"
#include "mecari/testing/corpus.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::protobuf_matchers::EqualsProto;

TEST(CaseFoldDictionaryTest, BasicTest) {
  TextDictionary text_dictionary;

  auto add = [&](absl::string_view surface, absl::string_view pron) {
    AddEntry(surface, pron, &text_dictionary);
  };

  add("Hello", "1");
  add("hello", "2");
  add("WORLD", "3");
  add("WORLD", "3");  // dup.
  add("This", "5");
  add("あいう", "6");
  add("NO", "7");
  add("No", "8");  // no case-folded form; should be added
  add("SYSTEM", "9");
  add("System", "9");
  add("LiSA", "10");  // mixed-case, left as-is

  ABSL_EXPECT_OK(CaseFoldDictionary(&text_dictionary));
  EXPECT_THAT(text_dictionary, EqualsProto(R"pb(
                entries {
                  surface: "Hello"
                  pron_parts { pron: "1" }
                }
                entries {
                  surface: "hello"
                  pron_parts { pron: "2" }
                }
                entries {
                  surface: "world"
                  pron_parts { pron: "3" }
                }
                entries {
                  surface: "this"
                  pron_parts { pron: "5" }
                }
                entries {
                  surface: "あいう"
                  pron_parts { pron: "6" }
                }
                entries {
                  surface: "NO"
                  pron_parts { pron: "7" }
                }
                entries {
                  surface: "No"
                  pron_parts { pron: "8" }
                }
                entries {
                  surface: "system"
                  pron_parts { pron: "9" }
                }
                entries {
                  surface: "LiSA"
                  pron_parts { pron: "10" }
                }
                entries {
                  surface: "no"
                  pron_parts { pron: "8" }
                }
              )pb"));
}

TEST(CaseFoldDictionaryTest, MultipleSurfacesSamePron) {
  TextDictionary text_dictionary;
  AddEntry("DON'T", "1", &text_dictionary);
  AddEntry("Don't", "1", &text_dictionary);

  ABSL_EXPECT_OK(CaseFoldDictionary(&text_dictionary));
  EXPECT_THAT(text_dictionary, EqualsProto(R"pb(
                entries {
                  surface: "don't"
                  pron_parts { pron: "1" }
                }
              )pb"));
}

TEST(CaseFoldDictionaryTest, MultipleSurfacesMultiplePronsMixedCase) {
  TextDictionary text_dictionary;
  AddEntry("LiSA", "1", &text_dictionary);
  AddEntry("LISA", "2", &text_dictionary);

  ABSL_EXPECT_OK(CaseFoldDictionary(&text_dictionary));
  EXPECT_THAT(text_dictionary, EqualsProto(R"pb(
                entries {
                  surface: "LiSA"
                  pron_parts { pron: "1" }
                }
                entries {
                  surface: "LISA"
                  pron_parts { pron: "2" }
                }
              )pb"));
}

TEST(CaseFoldDictionaryTest, SurfacesWithPunctuation) {
  TextDictionary text_dictionary;
  AddEntry("Dr.", "1", &text_dictionary);
  AddEntry("Wi-Fi", "2", &text_dictionary);

  ABSL_ASSERT_OK(CaseFoldDictionary(&text_dictionary));
  EXPECT_THAT(text_dictionary, EqualsProto(R"pb(
                entries {
                  surface: "Dr."
                  pron_parts { pron: "1" }
                }
                entries {
                  surface: "Wi-Fi"
                  pron_parts { pron: "2" }
                }
                entries {
                  surface: "dr."
                  pron_parts { pron: "1" }
                }
                entries {
                  surface: "wi-fi"
                  pron_parts { pron: "2" }
                }
              )pb"));
}

TEST(CaseFoldDictionaryTest, MixedCase) {
  TextDictionary text_dictionary;
  AddEntry("mA", "1", &text_dictionary);

  ABSL_ASSERT_OK(CaseFoldDictionary(&text_dictionary));
  EXPECT_THAT(text_dictionary, EqualsProto(R"pb(
                entries {
                  surface: "mA"
                  pron_parts { pron: "1" }
                }
              )pb"));
}

TEST(RemoveUnnecessaryVocabTest, BasicTest) {
  TextDictionary text_dictionary;
  TrainingCorpus corpus;
  auto& corpus_sentence = *corpus.add_sentences();
  AddEntry("A", "a", &text_dictionary);

  // Remove "A:A" as surface "A" appears in the corpus and its pron is always
  // "a".
  AddEntry("A", "A", &text_dictionary);
  AddToken("A", "a", &corpus_sentence);

  // "B:b, B:B" are both kept, as they appear in the corpus.
  AddEntry("B", "b", &text_dictionary);
  AddEntry("B", "B", &text_dictionary);
  AddToken("B", "b", &corpus_sentence);
  AddToken("B", "B", &corpus_sentence);

  // "C" is kept, as they are not in the corpus.
  // TODO: We want to heuristically disambiguate the pron in this case.
  AddEntry("C", "c", &text_dictionary);
  AddEntry("C", "C", &text_dictionary);

  // Kept because it only appears the in the corpus as "*"
  AddEntry("zz", "z", &text_dictionary);
  AddToken("zz", "*", &corpus_sentence);

  ABSL_EXPECT_OK(RemoveUnnecessaryVocab(corpus, &text_dictionary));
  ASSERT_EQ(6, text_dictionary.entries_size());
  EXPECT_EQ("A", text_dictionary.entries(0).surface());
  EXPECT_EQ("a", text_dictionary.entries(0).pron_parts(0).pron());
  EXPECT_EQ("B", text_dictionary.entries(1).surface());
  EXPECT_EQ("b", text_dictionary.entries(1).pron_parts(0).pron());
  EXPECT_EQ("B", text_dictionary.entries(2).surface());
  EXPECT_EQ("B", text_dictionary.entries(2).pron_parts(0).pron());
  EXPECT_EQ("C", text_dictionary.entries(3).surface());
  EXPECT_EQ("c", text_dictionary.entries(3).pron_parts(0).pron());
  EXPECT_EQ("C", text_dictionary.entries(4).surface());
  EXPECT_EQ("C", text_dictionary.entries(4).pron_parts(0).pron());
  EXPECT_EQ("zz", text_dictionary.entries(5).surface());
  EXPECT_EQ("z", text_dictionary.entries(5).pron_parts(0).pron());
}

TEST(RemoveUnnecessaryVocabTest, SilAndEmpty) {
  TextDictionary dictionary;
  AddEntry("-", "sil-s", &dictionary);
  AddEntry("-", "sil-m", &dictionary);
  AddEntry("-", kEmptyPron, &dictionary);
  const auto original_dictionary = dictionary;

  TrainingCorpus corpus;
  auto& sentence = *corpus.add_sentences();
  AddToken("-", kAnySil, &sentence)->set_token_type(Token::COMPOUND);
  AddToken("-", kEmptyPron, &sentence);
  const auto original_corpus = corpus;
  ABSL_ASSERT_OK(RemoveUnnecessaryVocab(corpus, &dictionary));

  EXPECT_THAT(dictionary, EqualsProto(original_dictionary));
}

TEST(RemoveUnnecessaryVocabTest, SilAndEmptyCompound) {
  TextDictionary dictionary;
  AddEntry("-", "sil-s", &dictionary);
  AddEntry("-", "sil-m", &dictionary);
  AddEntry("[", "sil-s", &dictionary);
  AddEntry("[", "sil-m", &dictionary);
  AddEntry("[", kEmptyPron, &dictionary);
  const auto original_dictionary = dictionary;

  TrainingCorpus corpus;
  auto& sentence = *corpus.add_sentences();
  AddToken("-", kEmptyPron, &sentence);
  AddToken("[", "sil-s", &sentence);
  AddToken("-[", kAnySil, &sentence)->set_token_type(Token::COMPOUND);
  const auto original_corpus = corpus;
  ABSL_ASSERT_OK(RemoveUnnecessaryVocab(corpus, &dictionary));

  EXPECT_THAT(dictionary, EqualsProto(original_dictionary));
}

TEST(RemoveUnnecessaryVocabTest, CaseInsensitive) {
  TextDictionary dictionary;
  AddEntry("sr", "しにあ", &dictionary);
  const auto original_dictionary = dictionary;

  TrainingCorpus corpus;
  auto& sentence = *corpus.add_sentences();
  AddToken("Sr", "しにあ", &sentence);
  const auto original_corpus = corpus;
  ABSL_ASSERT_OK(RemoveUnnecessaryVocab(corpus, &dictionary));

  EXPECT_THAT(dictionary, EqualsProto(original_dictionary));
}

}  // namespace
}  // namespace mecari
