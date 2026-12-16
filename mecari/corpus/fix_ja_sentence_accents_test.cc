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

#include "mecari/corpus/fix_ja_sentence_accents.h"

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "mecari/testing/parse_text_proto.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::mecari::ParseTextProtoOrDie;
using ::protobuf_matchers::EqualsProto;

// ^いん!ど (down-pitch on ん).
constexpr char kIndoOnN[] = R"pb(
  tokens {
    surface: "インド"
    pron_parts {
      pron: "いんど"
      accent { begin_group: true type: 2 }
    }
  }
)pb";

// ^い!んど
constexpr char kIndoOnI[] = R"pb(
  tokens {
    surface: "インド"
    pron_parts {
      pron: "いんど"
      accent { begin_group: true type: 1 }
    }
  }
)pb";

TEST(FixAccentsOnInvalidMoraTest, TokyoShiftsDownPitchOffSpecialMora) {
  AnnotatedSentence sentence = ParseTextProtoOrDie(kIndoOnN);
  FixAccentsOnInvalidMora(&sentence, AccentSystem::kTokyo);
  EXPECT_THAT(sentence, EqualsProto(kIndoOnI));

  // Tokyo is the default.
  AnnotatedSentence default_sentence = ParseTextProtoOrDie(kIndoOnN);
  FixAccentsOnInvalidMora(&default_sentence);
  EXPECT_THAT(default_sentence, EqualsProto(kIndoOnI));
}

TEST(FixAccentsOnInvalidMoraTest, KeihanKeepsDownPitchOnSpecialMora) {
  AnnotatedSentence sentence = ParseTextProtoOrDie(kIndoOnN);
  FixAccentsOnInvalidMora(&sentence, AccentSystem::kKeihan);
  EXPECT_THAT(sentence, EqualsProto(kIndoOnN));
}

// A continuation part right after a sil becomes a phrase start. It keeps the
// (propagated) Keihan-type register it had: before the down-pitch of a
// low-onset phrase its pitch is low, so `^L` is the closest phrase start.
TEST(FixupAccentsTest, PhraseStartAfterSilKeepsRegister) {
  AnnotatedSentence sentence = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "空"
      pron_parts {
        pron: "そら"
        accent { begin_group: true low_onset: true }
      }
    }
    tokens {
      surface: "、"
      pron_parts { pron: "sil" }
    }
    tokens {
      surface: "を"
      pron_parts {
        pron: "お"
        accent { low_onset: true }
      }
    }
  )pb");
  FixupAccents(&sentence);
  EXPECT_THAT(sentence.tokens(2).pron_parts(0).accent(),
              EqualsProto(R"pb(begin_group: true low_onset: true)pb"));
}

// ... except when that would make an L1 (no such label): then it becomes a
// high-onset phrase start.
TEST(FixupAccentsTest, PhraseStartAfterSilNeverBecomesL1) {
  AnnotatedSentence sentence = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "そ"
      pron_parts {
        pron: "そ"
        accent { begin_group: true low_onset: true }
      }
    }
    tokens {
      surface: "、"
      pron_parts { pron: "sil" }
    }
    tokens {
      surface: "ら"
      pron_parts {
        pron: "ら"
        accent { type: 1 low_onset: true }
      }
    }
  )pb");
  FixupAccents(&sentence);
  EXPECT_THAT(sentence.tokens(2).pron_parts(0).accent(),
              EqualsProto(R"pb(begin_group: true type: 1)pb"));
}

}  // namespace
}  // namespace mecari
