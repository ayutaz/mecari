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

#include "mecari/corpus/resegment_sentence.h"

#include "absl/status/status_matchers.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/japanese_analyzer_linear.h"
#include "mecari/japanese_analyzer_linear_file_loader.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "mecari/testing/get_runfiles_dir.h"
#include "mecari/testing/parse_text_proto.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::mecari::ParseTextProtoOrDie;
using ::protobuf_matchers::EqualsProto;

constexpr char kTestModelPath[] = "mecari/mecari/corpus/testdata/test.model";

const JapaneseAnalyzerLinear<JapaneseLatticeMecari>& TestAnalyzer() {
  static const auto* const kAnalyzer =
      new JapaneseAnalyzerLinear<JapaneseLatticeMecari>(
          LoadJapaneseAnalyzerLinear(
              ::mecari::testing::GetDataDependencyFilepath(kTestModelPath)));
  return *kAnalyzer;
}

TEST(ResegmentSentenceTest, Basic) {
  const AnnotatedSentence input_sentence = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "Drカー"
      pron_parts {
        pron: "どくたー"
        accent { begin_group: true }
      }
      pron_parts {
        pron: "かー"
        accent { type: 1 }
      }
    }
  )pb");
  TrainingCorpus output, failed;
  ABSL_ASSERT_OK(ResegmentSentence(TestAnalyzer(), input_sentence, "",
                                   /*fallback_without_accents=*/false, &output,
                                   &failed));
  EXPECT_THAT(output, EqualsProto(R"pb(
                sentences {
                  tokens {
                    surface: "Dr"
                    pron_parts {
                      pron: "どくたー"
                      lex_accent_type: 1
                      accent { begin_group: true }
                    }
                    summary: "Drカー:^どくたー >か!ー"
                  }
                  tokens {
                    surface: "カー"
                    pron_parts {
                      pron: "かー"
                      lex_accent_type: 1
                      accent { type: 1 }
                    }
                  }
                }
              )pb"));
  EXPECT_THAT(failed, EqualsProto(R"pb()pb"));
}

TEST(ResegmentSentenceTest, Basic2) {
  const AnnotatedSentence input_sentence = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "Drカー"
      pron_parts {
        pron: "どくたー"
        accent { begin_group: true type: 3 }
      }
      pron_parts {
        pron: "かー"
        accent {}
      }
    }
  )pb");
  TrainingCorpus output, failed;
  ABSL_ASSERT_OK(ResegmentSentence(TestAnalyzer(), input_sentence, "",
                                   /*fallback_without_accents=*/false, &output,
                                   &failed));
  EXPECT_THAT(output, EqualsProto(R"pb(
                sentences {
                  tokens {
                    surface: "Dr"
                    pron_parts {
                      pron: "どくたー"
                      lex_accent_type: 1
                      accent { begin_group: true type: 3 }
                    }
                    summary: "Drカー:^どくた!ー >かー"
                  }
                  tokens {
                    surface: "カー"
                    pron_parts {
                      pron: "かー"
                      lex_accent_type: 1
                      accent {}
                    }
                  }
                }
              )pb"));
  EXPECT_THAT(failed, EqualsProto(R"pb()pb"));
}

// ^どくたー! (down-pitch on ー): Tokyo shifts it to ^どくた!ー after
// re-segmentation, Keihan keeps it.
TEST(ResegmentSentenceTest, SpecialMoraDownPitchDependsOnAccentSystem) {
  const AnnotatedSentence input_sentence = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "Drカー"
      pron_parts {
        pron: "どくたー"
        accent { begin_group: true type: 4 }
      }
      pron_parts {
        pron: "かー"
        accent {}
      }
    }
  )pb");
  const auto first_part_type = [](const TrainingCorpus& corpus) {
    return corpus.sentences(0).tokens(0).pron_parts(0).accent().type();
  };

  TrainingCorpus tokyo, tokyo_failed;
  ABSL_ASSERT_OK(ResegmentSentence(TestAnalyzer(), input_sentence, "",
                                   /*fallback_without_accents=*/false, &tokyo,
                                   &tokyo_failed, AccentSystem::kTokyo));
  ASSERT_EQ(tokyo.sentences_size(), 1);
  EXPECT_EQ(first_part_type(tokyo), 3);

  TrainingCorpus keihan, keihan_failed;
  ABSL_ASSERT_OK(ResegmentSentence(TestAnalyzer(), input_sentence, "",
                                   /*fallback_without_accents=*/false, &keihan,
                                   &keihan_failed, AccentSystem::kKeihan));
  ASSERT_EQ(keihan.sentences_size(), 1);
  EXPECT_EQ(first_part_type(keihan), 4);
  EXPECT_THAT(keihan_failed, EqualsProto(R"pb()pb"));
}

// Re-segmentation keeps the Keihan-type register of the phrase start and
// propagates it to the continuation parts of the new tokens, up to the
// down-pitch.
TEST(ResegmentSentenceTest, KeepsAndPropagatesKeihanRegister) {
  // ^Lどくたー かー: the continuation part is not yet propagated.
  const AnnotatedSentence flat = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "Drカー"
      pron_parts {
        pron: "どくたー"
        accent { begin_group: true low_onset: true }
      }
      pron_parts {
        pron: "かー"
        accent {}
      }
    }
  )pb");
  TrainingCorpus output, failed;
  ABSL_ASSERT_OK(ResegmentSentence(TestAnalyzer(), flat, "",
                                   /*fallback_without_accents=*/false, &output,
                                   &failed, AccentSystem::kKeihan));
  EXPECT_THAT(output, EqualsProto(R"pb(
                sentences {
                  tokens {
                    surface: "Dr"
                    pron_parts {
                      pron: "どくたー"
                      lex_accent_type: 1
                      accent { begin_group: true low_onset: true }
                    }
                    summary: "Drカー:^Lどくたー >かー"
                  }
                  tokens {
                    surface: "カー"
                    pron_parts {
                      pron: "かー"
                      lex_accent_type: 1
                      accent { low_onset: true }
                    }
                  }
                }
              )pb"));
  EXPECT_THAT(failed, EqualsProto(R"pb()pb"));

  // ^Lどくた!ー かー: the part after the down-pitch is register-free.
  AnnotatedSentence with_down_pitch = flat;
  with_down_pitch.mutable_tokens(0)
      ->mutable_pron_parts(0)
      ->mutable_accent()
      ->set_type(3);
  with_down_pitch.mutable_tokens(0)
      ->mutable_pron_parts(1)
      ->mutable_accent()
      ->set_low_onset(true);
  TrainingCorpus output2, failed2;
  ABSL_ASSERT_OK(ResegmentSentence(TestAnalyzer(), with_down_pitch, "",
                                   /*fallback_without_accents=*/false, &output2,
                                   &failed2, AccentSystem::kKeihan));
  ASSERT_EQ(output2.sentences_size(), 1);
  ASSERT_EQ(output2.sentences(0).tokens_size(), 2);
  const auto& head = output2.sentences(0).tokens(0).pron_parts(0).accent();
  EXPECT_TRUE(head.begin_group());
  EXPECT_TRUE(head.low_onset());
  EXPECT_EQ(head.type(), 3);
  EXPECT_FALSE(
      output2.sentences(0).tokens(1).pron_parts(0).accent().low_onset());
  EXPECT_THAT(failed2, EqualsProto(R"pb()pb"));
}

}  // namespace
}  // namespace mecari
