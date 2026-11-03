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

#include "mecari/lexicon/builder/japanese_dictionary_extract_lseq.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/testing/corpus.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::protobuf_matchers::EqualsProto;

TEST(DictionaryExtractLseq, PrunesUnambiguousLseq) {
  TextDictionary text_dictionary;
  AddEntry("JR", "じぇーあーる", &text_dictionary);
  TrainingCorpus extracted_corpus;
  ABSL_ASSERT_OK_AND_ASSIGN(
      TextDictionary extracted_dictionary,
      DictionaryExtractLseq(text_dictionary, extracted_corpus));
  EXPECT_THAT(text_dictionary, EqualsProto(R"pb()pb"));
  EXPECT_THAT(extracted_dictionary, EqualsProto(R"pb(
                entries {
                  surface: "JR"
                  pron_parts { pron: "じぇー" lex_accent_type: 1 spelling: "J" }
                  pron_parts { pron: "あーる" lex_accent_type: 1 spelling: "R" }
                }
              )pb"));
  EXPECT_THAT(extracted_corpus, EqualsProto(R"pb(
                sentences {
                  tokens {
                    surface: "JR"
                    pron_parts { pron: "じぇーあーる" }
                    token_type: COMPOUND
                  }
                }
              )pb"));
}

TEST(DictionaryExtractLseq, PreservesAmbiguousCaseFoldedLseq) {
  TextDictionary text_dictionary;
  AddEntry("JR", "じぇーあーる", &text_dictionary);
  AddEntry("jr", "じゅにあ", &text_dictionary);
  TrainingCorpus extracted_corpus;
  ABSL_ASSERT_OK_AND_ASSIGN(
      TextDictionary extracted_dictionary,
      DictionaryExtractLseq(text_dictionary, extracted_corpus));

  // "JR" is normalized but not removed.
  // If it were removed, the analyzer would case-fold "JR" at lattice
  // construction time and find the non-LSEQ "jr" entry.
  EXPECT_THAT(
      text_dictionary,
      EqualsProto(
          R"pb(
            entries {
              surface: "JR"
              pron_parts { pron: "じぇー" lex_accent_type: 1 spelling: "J" }
              pron_parts { pron: "あーる" lex_accent_type: 1 spelling: "R" }
            }
            entries {
              surface: "jr"
              pron_parts { pron: "じゅにあ" }
            })pb"));
  EXPECT_THAT(extracted_dictionary, EqualsProto(R"pb()pb"));
  EXPECT_THAT(extracted_corpus, EqualsProto(R"pb()pb"));
}

TEST(DictionaryExtractLseq, PreservesMixedCaseLseq) {
  TextDictionary text_dictionary;
  AddEntry("iOS", "あいおーえす", &text_dictionary);
  TrainingCorpus extracted_corpus;
  ABSL_ASSERT_OK_AND_ASSIGN(
      TextDictionary extracted_dictionary,
      DictionaryExtractLseq(text_dictionary, extracted_corpus));
  EXPECT_THAT(text_dictionary, EqualsProto(R"pb(
                entries {
                  surface: "iOS"
                  pron_parts { pron: "あい" lex_accent_type: 1 spelling: "i" }
                  pron_parts { pron: "おー" lex_accent_type: 1 spelling: "O" }
                  pron_parts { pron: "えす" lex_accent_type: 1 spelling: "S" }
                }
              )pb"));
  EXPECT_THAT(extracted_dictionary, EqualsProto(R"pb()pb"));
  EXPECT_THAT(extracted_corpus, EqualsProto(R"pb()pb"));
}

TEST(DictionaryExtractLseq, HandlesAmbiguousAndUnambiguousOverlappingEntries) {
  TextDictionary text_dictionary;
  AddEntry("iOS", "あいおーえす", &text_dictionary);
  AddEntry("OS", "おーす", &text_dictionary);
  AddEntry("OS", "おーえす", &text_dictionary);
  AddEntry("os", "おーす", &text_dictionary);
  AddEntry("I", "あい", &text_dictionary);
  AddEntry("I", "いち", &text_dictionary);
  AddEntry("i", "あい", &text_dictionary);
  TrainingCorpus extracted_corpus;
  ABSL_ASSERT_OK_AND_ASSIGN(
      TextDictionary extracted_dictionary,
      DictionaryExtractLseq(text_dictionary, extracted_corpus));

  EXPECT_THAT(
      text_dictionary,
      EqualsProto(
          R"pb(
            entries {
              surface: "iOS"
              pron_parts { pron: "あい" lex_accent_type: 1 spelling: "i" }
              pron_parts { pron: "おー" lex_accent_type: 1 spelling: "O" }
              pron_parts { pron: "えす" lex_accent_type: 1 spelling: "S" }
            }
            entries {
              surface: "OS"
              pron_parts { pron: "おーす" }
            }
            entries {
              surface: "OS"
              pron_parts { pron: "おー" lex_accent_type: 1 spelling: "O" }
              pron_parts { pron: "えす" lex_accent_type: 1 spelling: "S" }
            }
            entries {
              surface: "os"
              pron_parts { pron: "おーす" }
            }
            entries {
              surface: "I"
              pron_parts { pron: "あい" lex_accent_type: 1 }
            }
            entries {
              surface: "I"
              pron_parts { pron: "いち" }
            }
          )pb"));
  EXPECT_THAT(extracted_dictionary,
              EqualsProto(
                  R"pb(
                    entries {
                      surface: "i"
                      pron_parts { pron: "あい" lex_accent_type: 1 }
                    }
                  )pb"));
  EXPECT_THAT(extracted_corpus, EqualsProto(
                                    R"pb(
                                      sentences {
                                        tokens {
                                          surface: "i"
                                          pron_parts { pron: "あい" }
                                          token_type: COMPOUND
                                        }
                                      }
                                    )pb"));
}

}  // namespace
}  // namespace mecari
