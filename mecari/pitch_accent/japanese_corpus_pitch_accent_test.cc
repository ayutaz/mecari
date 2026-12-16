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

#include "mecari/pitch_accent/japanese_corpus_pitch_accent.h"

#include <vector>

#include "absl/log/check.h"
#include "absl/status/status_matchers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/japanese_mcorpus_format.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "mecari/special_prons.h"
#include "mecari/testing/parse_text_proto.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::absl_testing::StatusIs;
using ::mecari::ParseTextProtoOrDie;
using ::protobuf_matchers::EqualsProto;
using ::testing::ElementsAre;

TEST(IsPronAccentAnnotationAllowedTest, AnnotatedSentence) {
  AnnotatedSentence s;
  EXPECT_FALSE(IsPronAccentAnnotationAllowed(s));

  auto* token = s.add_tokens();
  EXPECT_FALSE(IsPronAccentAnnotationAllowed(s));

  auto* pron = token->add_pron_parts();
  EXPECT_FALSE(IsPronAccentAnnotationAllowed(s));

  pron->mutable_accent();
  EXPECT_TRUE(IsPronAccentAnnotationAllowed(s));
}

TEST(IsPronAccentAnnotationAllowedTest, Token) {
  Token token;
  auto* pron_part = token.add_pron_parts();

  pron_part->set_pron("あ");
  EXPECT_TRUE(IsPronAccentAnnotationAllowed(*pron_part));

  pron_part->set_pron(absl::StrCat(kAnySil, "-test"));
  EXPECT_FALSE(IsPronAccentAnnotationAllowed(*pron_part));

  pron_part->set_pron(kUnkPron);
  EXPECT_FALSE(IsPronAccentAnnotationAllowed(*pron_part));

  pron_part->set_pron(kEmptyPron);
  EXPECT_FALSE(IsPronAccentAnnotationAllowed(*pron_part));
}

TEST(PopulateFlatAccentsInPronPartsTest, BasicTest) {
  Token token;
  token.add_pron_parts()->set_pron("あ");
  token.add_pron_parts()->set_pron(kAnySil);
  PopulateFlatAccentsInPronParts(token.mutable_pron_parts());
  EXPECT_TRUE(token.pron_parts(0).has_accent());
  EXPECT_FALSE(token.pron_parts(1).has_accent());
}

// Returns the low_onset of every pron part with an accent, in order.
std::vector<bool> LowOnsets(const AnnotatedSentence& sentence) {
  std::vector<bool> result;
  for (const auto& token : sentence.tokens())
    for (const auto& part : token.pron_parts())
      if (part.has_accent()) result.push_back(part.accent().low_onset());
  return result;
}

AnnotatedSentence ParseMcorpusOrDie(absl::string_view mcorpus) {
  AnnotatedSentence sentence;
  CHECK_OK(ParseMcorpusSentence(mcorpus, &sentence));
  return sentence;
}

// Reading mcorpus propagates the register of `^L` to the continuation parts.
TEST(PropagateAccentRegisterTest, McorpusReaderPropagatesToParticle) {
  const AnnotatedSentence sentence =
      ParseMcorpusOrDie("空(^Lそら)を(お)見る(^Lみる)");
  ASSERT_EQ(sentence.tokens_size(), 3);
  EXPECT_TRUE(sentence.tokens(0).pron_parts(0).accent().begin_group());
  EXPECT_TRUE(sentence.tokens(0).pron_parts(0).accent().low_onset());
  EXPECT_FALSE(sentence.tokens(1).pron_parts(0).accent().begin_group());
  EXPECT_TRUE(sentence.tokens(1).pron_parts(0).accent().low_onset());
  EXPECT_THAT(LowOnsets(sentence), ElementsAre(true, true, true));
}

// Parts after the down-pitch are register-free (canonical low_onset=false).
TEST(PropagateAccentRegisterTest, McorpusReaderStopsAtDownPitch) {
  const AnnotatedSentence sentence = ParseMcorpusOrDie("雨(^Lあめ!)が(が)");
  ASSERT_EQ(sentence.tokens_size(), 2);
  EXPECT_TRUE(sentence.tokens(0).pron_parts(0).accent().low_onset());
  EXPECT_EQ(sentence.tokens(0).pron_parts(0).accent().type(), 2);
  EXPECT_FALSE(sentence.tokens(1).pron_parts(0).accent().low_onset());
}

TEST(PropagateAccentRegisterTest, DownPitchOnContinuationKeepsRegister) {
  AnnotatedSentence sentence = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "空"
      pron_parts {
        pron: "そら"
        accent { begin_group: true low_onset: true }
      }
    }
    tokens {
      surface: "が"
      pron_parts {
        pron: "が"
        accent { type: 1 }
      }
    }
    tokens {
      surface: "を"
      pron_parts {
        pron: "お"
        accent { low_onset: true }
      }
    }
  )pb");
  PropagateAccentRegister(&sentence);
  // The part holding the down-pitch is still before it; the next is after.
  EXPECT_THAT(LowOnsets(sentence), ElementsAre(true, true, false));
}

TEST(PropagateAccentRegisterTest, PhraseStartResetsRegister) {
  AnnotatedSentence sentence = ParseMcorpusOrDie(
      "空(^Lそら)を(お)見る(^みる)と(と)。{sil}雨(^Lあめ!)が(が)");
  EXPECT_THAT(LowOnsets(sentence),
              ElementsAre(true, true, false, false, true, false));
}

// Continuation parts take the register of their phrase start, whatever they
// had before (e.g. from LTSV, which marks the register on phrase starts only).
TEST(PropagateAccentRegisterTest, OverridesContinuationRegister) {
  AnnotatedSentence sentence = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "飴"
      pron_parts {
        pron: "あめ"
        accent { begin_group: true }
      }
    }
    tokens {
      surface: "が"
      pron_parts {
        pron: "が"
        accent { low_onset: true }
      }
    }
  )pb");
  PropagateAccentRegister(&sentence);
  EXPECT_THAT(LowOnsets(sentence), ElementsAre(false, false));
}

// A Tokyo-type model cannot learn the low-onset register: training data with
// `^L` is an error for it.
TEST(ValidateAccentRegisterTest, LowOnsetOnlyForKeihan) {
  const AnnotatedSentence keihan = ParseMcorpusOrDie("空(^Lそら)を(お)");
  const AnnotatedSentence tokyo = ParseMcorpusOrDie("空(^そ!ら)を(お)");
  EXPECT_THAT(ValidateAccentRegister(keihan, AccentSystem::kTokyo),
              StatusIs(absl::StatusCode::kInvalidArgument));
  ABSL_EXPECT_OK(ValidateAccentRegister(keihan, AccentSystem::kKeihan));
  ABSL_EXPECT_OK(ValidateAccentRegister(tokyo, AccentSystem::kTokyo));
  ABSL_EXPECT_OK(ValidateAccentRegister(tokyo, AccentSystem::kKeihan));
}

// Tokyo-type sentences (no `^L`) are unchanged.
TEST(PropagateAccentRegisterTest, TokyoSentenceUnchanged) {
  const AnnotatedSentence original = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "今日"
      pron_parts {
        pron: "きょー"
        accent { begin_group: true type: 1 }
      }
    }
    tokens {
      surface: "は"
      pron_parts {
        pron: "わ"
        accent {}
      }
    }
    tokens {
      surface: "。"
      pron_parts { pron: "sil" }
    }
  )pb");
  AnnotatedSentence sentence = original;
  PropagateAccentRegister(&sentence);
  EXPECT_THAT(sentence, EqualsProto(original));
  EXPECT_EQ(sentence.SerializeAsString(), original.SerializeAsString());
}

}  // namespace
}  // namespace mecari
