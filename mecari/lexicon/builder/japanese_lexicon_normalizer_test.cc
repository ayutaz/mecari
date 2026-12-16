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

#include "mecari/lexicon/builder/japanese_lexicon_normalizer.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/testing/parse_text_proto.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::IsOkAndHolds;
using ::mecari::ParseTextProtoOrDie;
using ::protobuf_matchers::EqualsProto;

TEST(NormalizeJapaneseLexiconTest, MergesAccentsInMultipartProns) {
  const mecari::TextDictionary input = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "AB"
      pron_parts { pron: "あ" lex_accent_type: 1 }
      pron_parts { pron: "び" lex_accent_type: 1 }
    }
    entries {
      surface: "AB"
      pron_parts { pron: "あ" lex_accent_type: 1 }
      pron_parts { pron: "び" lex_accent_type: 2 }
    }
  )pb");
  const mecari::TextDictionary expected_output = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "AB"
      pron_parts { pron: "あ" lex_accent_type: 1 }
      pron_parts {
        pron: "び"
        lex_accent_type: [ 1, 2 ]
      }
    }
  )pb");

  EXPECT_THAT(NormalizeJapaneseLexicon(input),
              IsOkAndHolds(EqualsProto(expected_output)));
}

// Entries that differ only in their Keihan-type lexical accents (e.g. rows of
// different POS, whose MeCab info is removed) become one entry with the union
// of the accents, like the Tokyo-type ones.
TEST(NormalizeJapaneseLexiconTest, MergesKeihanLexAccents) {
  const mecari::TextDictionary input = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "あおい"
      pron_parts {
        pron: "あおい"
        lex_accent_type: 0
        keihan_lex_accent { type: 0 low_onset: true }
      }
      pos: "名詞"
    }
    entries {
      surface: "あおい"
      pron_parts {
        pron: "あおい"
        lex_accent_type: 2
        keihan_lex_accent { type: 0 }
      }
      pos: "形容詞"
    }
    entries {
      surface: "あおい"
      pron_parts { pron: "あおい" lex_accent_type: 0 }
      pos: "固有名詞"
    }
    entries {
      surface: "あおい"
      pron_parts {
        pron: "あおい"
        keihan_lex_accent { type: 0 low_onset: true }
      }
      pos: "名詞"
    }
  )pb");
  const mecari::TextDictionary expected_output = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "あおい"
      pron_parts {
        pron: "あおい"
        lex_accent_type: [ 0, 2 ]
        keihan_lex_accent { type: 0 }
        keihan_lex_accent { type: 0 low_onset: true }
      }
    }
  )pb");

  EXPECT_THAT(NormalizeJapaneseLexicon(input,
                                       NormalizeJapaneseLexiconOptions{
                                           .remove_mecab_info = true,
                                       }),
              IsOkAndHolds(EqualsProto(expected_output)));
}

TEST(NormalizeJapaneseLexiconTest, MergesTags) {
  const mecari::TextDictionary input = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "!"
      pron_parts { pron: "かんたんふ" }
      tags: TAG_VERBATIM
    }
    entries {
      surface: "!"
      pron_parts { pron: "かんたんふ" }
      tags: TAG_EMOJI_CONCISE
    }
  )pb");
  const mecari::TextDictionary expected_output = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "!"
      pron_parts { pron: "かんたんふ" }
      tags: [ TAG_VERBATIM, TAG_EMOJI_CONCISE ]
    }
  )pb");

  EXPECT_THAT(NormalizeJapaneseLexicon(input),
              IsOkAndHolds(EqualsProto(expected_output)));
}

TEST(NormalizeJapaneseLexiconTest, RemovesStarPronsWhenNonStarPronsArePresent) {
  const mecari::TextDictionary input = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "a"
      pron_parts { pron: "あー" }
    }
    entries {
      surface: "a"
      pron_parts { pron: "*" }
      summary: "This entry will be removed"
    }
    entries {
      surface: "a"
      pron_parts { pron: "あ" }
    }
  )pb");
  const mecari::TextDictionary expected_output = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "a"
      pron_parts { pron: "あ" }
    }
    entries {
      surface: "a"
      pron_parts { pron: "あー" }
    }
  )pb");

  EXPECT_THAT(NormalizeJapaneseLexicon(input),
              IsOkAndHolds(EqualsProto(expected_output)));
}

TEST(NormalizeJapaneseLexiconTest, ClearsStarOnlyProns) {
  const mecari::TextDictionary input = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "a"
      pron_parts { pron: "*" }
    }
  )pb");
  const mecari::TextDictionary expected_output = ParseTextProtoOrDie(R"pb(
    entries { surface: "a" }
  )pb");

  EXPECT_THAT(NormalizeJapaneseLexicon(input),
              IsOkAndHolds(EqualsProto(expected_output)));
}

TEST(NormalizeJapaneseLexiconTest, MergesSummaries) {
  const mecari::TextDictionary input = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "a"
      pron_parts { pron: "あ" }
      summary: "summary 1"
    }
    entries {
      surface: "a"
      pron_parts { pron: "あ" }
      summary: "summary 2"
    }
  )pb");
  const mecari::TextDictionary expected_output = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "a"
      pron_parts { pron: "あ" }
      summary: "summary 1, summary 2"
    }
  )pb");

  EXPECT_THAT(NormalizeJapaneseLexicon(input),
              IsOkAndHolds(EqualsProto(expected_output)));
}

TEST(NormalizeJapaneseLexiconTest, MergesKeepAttribute) {
  const mecari::TextDictionary input = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "a"
      pron_parts { pron: "あ" }
    }
    entries {
      surface: "a"
      pron_parts { pron: "あ" }
      keep: true
    }
  )pb");
  const mecari::TextDictionary expected_output = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "a"
      pron_parts { pron: "あ" }
      keep: true
    }
  )pb");

  EXPECT_THAT(NormalizeJapaneseLexicon(input),
              IsOkAndHolds(EqualsProto(expected_output)));
}

TEST(NormalizeJapaneseLexiconTest, RemovesMecabInfo) {
  const mecari::TextDictionary input = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "a"
      pron_parts { pron: "あ" }
      pos: "名刺"
      lid: 10
    }
    entries {
      surface: "a"
      pron_parts { pron: "あ" }
    }
  )pb");
  const mecari::TextDictionary expected_output = ParseTextProtoOrDie(R"pb(
    entries {
      surface: "a"
      pron_parts { pron: "あ" }
    }
  )pb");

  EXPECT_THAT(NormalizeJapaneseLexicon(input,
                                       NormalizeJapaneseLexiconOptions{
                                           .remove_mecab_info = true,
                                       }),
              IsOkAndHolds(EqualsProto(expected_output)));
}

}  // namespace
}  // namespace mecari
