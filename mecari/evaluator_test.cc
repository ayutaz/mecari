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

#include "mecari/evaluator.h"

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/testing/parse_text_proto.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/structured_perceptron/evaluation.pb.h"

#define EXPECT_NOT_OK(expression) \
  EXPECT_THAT(expression, ::testing::Not(::absl_testing::IsOk()))

namespace mecari {
namespace evaluation {

using ::subako_nlp::evaluation::ConfusionMatrix;

using ::mecari::ParseTextProtoOrDie;
AnnotatedSentence MakeSentence(absl::Span<const absl::string_view> surface) {
  AnnotatedSentence s;
  for (const auto& w : surface) {
    auto* token = s.add_tokens();
    token->set_surface(w);
    token->add_pron_parts()->set_pron(w);
  }
  return s;
}

AnnotatedSentence MakeSentence(absl::Span<const absl::string_view> surface,
                               absl::Span<const absl::string_view> pron) {
  EXPECT_EQ(surface.size(), pron.size());
  AnnotatedSentence s;
  for (int i = 0; i < surface.size(); ++i) {
    auto* token = s.add_tokens();
    token->set_surface(surface[i]);
    token->add_pron_parts()->set_pron(pron[i]);
  }
  return s;
}

TEST(EvaluatorTest, BasicTest) {
  {
    const auto cmatrix =
        Evaluate(MakeSentence({"a", "b", "c"}), MakeSentence({"a", "b", "c"}))
            .value();
    EXPECT_EQ(1, cmatrix.exact());
    EXPECT_EQ(3, cmatrix.true_positive());
    EXPECT_EQ(0, cmatrix.false_positive());
    EXPECT_EQ(0, cmatrix.false_negative());
    EXPECT_EQ(0, cmatrix.true_negative());
  }

  {
    const auto cmatrix =
        Evaluate(MakeSentence({"a", "b", "c"}), MakeSentence({"a", "bc"}))
            .value();
    EXPECT_EQ(0, cmatrix.exact());
    EXPECT_EQ(1, cmatrix.true_positive());
    EXPECT_EQ(2 - 1, cmatrix.false_positive());
    EXPECT_EQ(3 - 1, cmatrix.false_negative());
    EXPECT_EQ(0, cmatrix.true_negative());
  }

  {
    const auto cmatrix =
        Evaluate(MakeSentence({"a", "bc"}), MakeSentence({"a", "b", "c"}))
            .value();
    EXPECT_EQ(0, cmatrix.exact());
    EXPECT_EQ(1, cmatrix.true_positive());
    EXPECT_EQ(3 - 1, cmatrix.false_positive());
    EXPECT_EQ(2 - 1, cmatrix.false_negative());
    EXPECT_EQ(0, cmatrix.true_negative());
  }

  {
    const auto cmatrix =
        Evaluate(MakeSentence({"abc"}), MakeSentence({"a", "b", "c"})).value();
    EXPECT_EQ(0, cmatrix.exact());
    EXPECT_EQ(0, cmatrix.true_positive());
    EXPECT_EQ(3, cmatrix.false_positive());
    EXPECT_EQ(1, cmatrix.false_negative());
    EXPECT_EQ(0, cmatrix.true_negative());
  }

  {
    const auto cmatrix =
        Evaluate(MakeSentence({"a", "b", "c"}), MakeSentence({"abc"})).value();
    EXPECT_EQ(0, cmatrix.exact());
    EXPECT_EQ(0, cmatrix.true_positive());
    EXPECT_EQ(1, cmatrix.false_positive());
    EXPECT_EQ(3, cmatrix.false_negative());
    EXPECT_EQ(0, cmatrix.true_negative());
  }
}

TEST(EvaluatorTest, EvaluateAllTest) {
  auto set_accent = [](const AnnotatedSentence& in, bool begin_group,
                       int type) {
    auto s = in;
    auto& token = *s.mutable_tokens(0);
    token.mutable_pron_parts(0)->mutable_accent()->set_begin_group(begin_group);
    token.mutable_pron_parts(0)->mutable_accent()->set_type(type);
    return s;
  };

  const auto o = MakeSentence({"a"});
  const auto p = MakeSentence({"a"});

  {
    const auto cmatrix = Evaluate(o, p, SEGMENTATION_PRON_ACCENT).value();
    EXPECT_EQ(0, cmatrix.exact());  // No accent label in oracle.
  }

  {
    const auto cmatrix =
        Evaluate(set_accent(o, true, 0), p, SEGMENTATION_PRON_ACCENT).value();
    EXPECT_EQ(1, cmatrix.exact());
  }

  {
    const auto cmatrix =
        Evaluate(o, set_accent(p, true, 0), SEGMENTATION_PRON_ACCENT).value();
    EXPECT_EQ(0, cmatrix.exact());  // No accent label in oracle.
  }

  {
    const auto cmatrix =
        Evaluate(set_accent(o, true, 2), p, SEGMENTATION_PRON_ACCENT).value();
    EXPECT_EQ(1, cmatrix.exact());
  }

  {
    const auto cmatrix =
        Evaluate(set_accent(o, true, 2), set_accent(p, true, 2),
                 SEGMENTATION_PRON_ACCENT)
            .value();
    EXPECT_EQ(1, cmatrix.exact());
  }

  {
    const auto cmatrix =
        Evaluate(set_accent(o, true, 1), set_accent(p, true, 2),
                 SEGMENTATION_PRON_ACCENT)
            .value();
    EXPECT_EQ(0, cmatrix.exact());
  }

  {
    const auto cmatrix =
        Evaluate(set_accent(o, false, 2), set_accent(p, true, 2),
                 SEGMENTATION_PRON_ACCENT)
            .value();
    EXPECT_EQ(0, cmatrix.exact());
  }

  {
    const auto cmatrix =
        Evaluate(set_accent(o, false, 2), set_accent(p, false, 2),
                 SEGMENTATION_PRON_ACCENT)
            .value();
    EXPECT_EQ(1, cmatrix.exact());
  }
}

// Keihan-type register is a phrase property: it is compared on phrase-start
// parts only.
TEST(EvaluatorTest, KeihanRegisterComparedOnPhraseStartOnly) {
  // 空(^?そら)を(お): `low` sets the register of the phrase start,
  // `particle_low` that of the continuation part.
  const auto make = [](bool low, bool particle_low) {
    AnnotatedSentence s = MakeSentence({"空", "を"}, {"そら", "お"});
    auto* head = s.mutable_tokens(0)->mutable_pron_parts(0)->mutable_accent();
    head->set_begin_group(true);
    head->set_low_onset(low);
    s.mutable_tokens(1)->mutable_pron_parts(0)->mutable_accent()->set_low_onset(
        particle_low);
    return s;
  };

  EXPECT_EQ(
      1, Evaluate(make(true, true), make(true, true), SEGMENTATION_PRON_ACCENT)
             .value()
             .exact());
  // Only the phrase-start register differs: a mismatch.
  EXPECT_EQ(
      0, Evaluate(make(true, true), make(false, true), SEGMENTATION_PRON_ACCENT)
             .value()
             .exact());
  EXPECT_EQ(0, Evaluate(make(false, false), make(true, false),
                        SEGMENTATION_PRON_ACCENT)
                   .value()
                   .exact());
  // Only the continuation register differs: not compared.
  EXPECT_EQ(
      1, Evaluate(make(true, true), make(true, false), SEGMENTATION_PRON_ACCENT)
             .value()
             .exact());
  // Accent-free metrics ignore the register.
  EXPECT_EQ(1, Evaluate(make(true, true), make(false, true), SEGMENTATION_PRON)
                   .value()
                   .exact());

  TrainingCorpus oracle, predicted;
  *oracle.add_sentences() = make(true, true);
  *predicted.add_sentences() = make(false, true);
  EXPECT_EQ(MispredictedOracleSentences(oracle, predicted,
                                        /*ignore_accents=*/false)
                .value()
                .sentences_size(),
            1);
}

TEST(EvaluatorTest, CompTest) {
  {
    const auto cmatrix = Evaluate(MakeSentence({"a"}, {"test1"}),
                                  MakeSentence({"a"}, {"test2"}), SEGMENTATION)
                             .value();
    EXPECT_EQ(1, cmatrix.exact());
    EXPECT_EQ(1, cmatrix.true_positive());
  }

  // Empty pron is ignored.
  {
    const auto cmatrix = Evaluate(MakeSentence({"a"}, {""}),
                                  MakeSentence({"a"}, {"test2"}), SEGMENTATION)
                             .value();
    EXPECT_EQ(1, cmatrix.exact());
    EXPECT_EQ(1, cmatrix.true_positive());
  }

  {
    const auto cmatrix = Evaluate(MakeSentence({"a"}, {"test1"}),
                                  MakeSentence({"a"}, {""}), SEGMENTATION)
                             .value();
    EXPECT_EQ(1, cmatrix.exact());
    EXPECT_EQ(1, cmatrix.true_positive());
  }

  // "*" pron is wildcard.
  {
    const auto cmatrix = Evaluate(MakeSentence({"a"}, {"*"}),
                                  MakeSentence({"a"}, {"test2"}), SEGMENTATION)
                             .value();
    EXPECT_EQ(1, cmatrix.exact());
    EXPECT_EQ(1, cmatrix.true_positive());
  }

  {
    const auto cmatrix = Evaluate(MakeSentence({"a"}, {"test1"}),
                                  MakeSentence({"a"}, {"*"}), SEGMENTATION)
                             .value();
    EXPECT_EQ(1, cmatrix.exact());
    EXPECT_EQ(1, cmatrix.true_positive());
  }

  {
    const auto cmatrix =
        Evaluate(MakeSentence({"a"}, {"test1"}), MakeSentence({"a"}, {"test2"}),
                 SEGMENTATION_PRON)
            .value();
    EXPECT_EQ(0, cmatrix.exact());
    EXPECT_EQ(0, cmatrix.true_positive());
  }
}

TEST(EvaluatorTest, EvaluatePronTest) {
  {
    const auto cmatrix =
        Evaluate(MakeSentence({"abc"}), MakeSentence({"abcd"}), PRON_1GRAM)
            .value();
    EXPECT_EQ(0, cmatrix.exact());
    EXPECT_EQ(3, cmatrix.true_positive());
    EXPECT_EQ(1, cmatrix.false_positive());
    EXPECT_EQ(0, cmatrix.false_negative());
    EXPECT_EQ(0, cmatrix.true_negative());
  }

  {
    const auto cmatrix =
        Evaluate(MakeSentence({"abc"}), MakeSentence({"abcd"}), PRON_2GRAM)
            .value();
    EXPECT_EQ(0, cmatrix.exact());
    EXPECT_EQ(2, cmatrix.true_positive());
    EXPECT_EQ(1, cmatrix.false_positive());
    EXPECT_EQ(0, cmatrix.false_negative());
    EXPECT_EQ(0, cmatrix.true_negative());
  }

  {
    const auto cmatrix =
        Evaluate(MakeSentence({"abc"}), MakeSentence({"abcd"}), PRON_3GRAM)
            .value();
    EXPECT_EQ(0, cmatrix.exact());
    EXPECT_EQ(1, cmatrix.true_positive());
    EXPECT_EQ(1, cmatrix.false_positive());
    EXPECT_EQ(0, cmatrix.false_negative());
    EXPECT_EQ(0, cmatrix.true_negative());
  }

  {
    const auto cmatrix =
        Evaluate(MakeSentence({"abc"}), MakeSentence({"abcd"}), PRON_4GRAM)
            .value();
    EXPECT_EQ(0, cmatrix.exact());
    EXPECT_EQ(0, cmatrix.true_positive());
    EXPECT_EQ(1, cmatrix.false_positive());
    EXPECT_EQ(0, cmatrix.false_negative());
    EXPECT_EQ(0, cmatrix.true_negative());
  }

  {
    const auto cmatrix =
        Evaluate(MakeSentence({"abcde"}), MakeSentence({"ace"}), PRON_1GRAM)
            .value();
    EXPECT_EQ(0, cmatrix.exact());
    EXPECT_EQ(3, cmatrix.true_positive());
    EXPECT_EQ(0, cmatrix.false_positive());
    EXPECT_EQ(2, cmatrix.false_negative());
    EXPECT_EQ(0, cmatrix.true_negative());
  }

  {
    const auto cmatrix =
        Evaluate(MakeSentence({"abcde"}), MakeSentence({"ace"}), PRON_2GRAM)
            .value();
    EXPECT_EQ(0, cmatrix.exact());
    EXPECT_EQ(0, cmatrix.true_positive());
    EXPECT_EQ(2, cmatrix.false_positive());
    EXPECT_EQ(4, cmatrix.false_negative());
    EXPECT_EQ(0, cmatrix.true_negative());
  }
}

TEST(EvaluatorTest, ConfusionMatrixTest) {
  ConfusionMatrix m;
  m.set_exact(1);
  m.set_true_positive(2);
  m.set_false_negative(3);
  m.set_false_positive(4);
  m.set_true_negative(5);

  m.Clear();

  EXPECT_EQ(0, m.exact());
  EXPECT_EQ(0, m.true_positive());
  EXPECT_EQ(0, m.false_negative());
  EXPECT_EQ(0, m.false_positive());
  EXPECT_EQ(0, m.true_negative());
}

TEST(EvaluatorTest, PartialLiteralToken_SameSegmentation) {
  AnnotatedSentence oracle = ParseTextProtoOrDie(R"pb(
    tokens { surface: "A" token_type: LITERAL }
    tokens {
      surface: "B"
      pron_parts { pron: "びー" }
    }
  )pb");
  AnnotatedSentence predicted = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "A"
      pron_parts { pron: "えー" }
    }
    tokens {
      surface: "B"
      pron_parts { pron: "びー" }
    }
  )pb");
  const auto cmatrix = Evaluate(oracle, predicted).value();
  EXPECT_EQ(1, cmatrix.exact());
  EXPECT_EQ(1, cmatrix.true_positive());
  EXPECT_EQ(0, cmatrix.false_positive());
  EXPECT_EQ(0, cmatrix.false_negative());
  EXPECT_EQ(0, cmatrix.true_negative());
}

TEST(EvaluatorTest, PartialLiteralToken_DifferentSegmentation) {
  AnnotatedSentence oracle = ParseTextProtoOrDie(R"pb(
    tokens { surface: "AB" token_type: LITERAL }
    tokens {
      surface: "C"
      pron_parts { pron: "しー" }
    }
  )pb");
  AnnotatedSentence predicted = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "A"
      pron_parts { pron: "えー" }
    }
    tokens {
      surface: "B"
      pron_parts { pron: "びー" }
    }
    tokens {
      surface: "C"
      pron_parts { pron: "しー" }
    }
  )pb");
  const auto cmatrix = Evaluate(oracle, predicted).value();
  EXPECT_EQ(1, cmatrix.exact());
  EXPECT_EQ(1, cmatrix.true_positive());
  EXPECT_EQ(0, cmatrix.false_positive());
  EXPECT_EQ(0, cmatrix.false_negative());
  EXPECT_EQ(0, cmatrix.true_negative());
}

TEST(EvaluatorTest, PartialAnySil) {
  AnnotatedSentence oracle = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "A"
      pron_parts { pron: "えー" }
    }
    tokens {
      surface: ":"
      pron_parts { pron: "sil" }
      token_type: COMPOUND
    }
    tokens {
      surface: "B"
      pron_parts { pron: "びー" }
    }
  )pb");
  AnnotatedSentence predicted = ParseTextProtoOrDie(R"pb(
    tokens {
      surface: "A"
      pron_parts { pron: "えー" }
    }
    tokens {
      surface: ":"
      pron_parts { pron: "sil-s" }
    }
    tokens {
      surface: "B"
      pron_parts { pron: "びー" }
    }
  )pb");
  const auto cmatrix = Evaluate(oracle, predicted).value();
  EXPECT_EQ(1, cmatrix.exact());
  EXPECT_EQ(3, cmatrix.true_positive());
  EXPECT_EQ(0, cmatrix.false_positive());
  EXPECT_EQ(0, cmatrix.false_negative());
  EXPECT_EQ(0, cmatrix.true_negative());
}

TEST(EvaluatorTest, AllMetricAggregatorMergeDeterministicOrder) {
  // Verifies that merging per-sentence aggregators in sequential order produces
  // bit-for-bit identical metrics to single-threaded sequential additions.
  const auto oracle1 = MakeSentence({"a", "b"});
  const auto pred1 = MakeSentence({"a", "bc"});
  const auto oracle2 = MakeSentence({"c", "d"});
  const auto pred2 = MakeSentence({"c", "d"});

  AllMetricAggregator sequential_agg;
  ABSL_ASSERT_OK(sequential_agg.Add(oracle1, pred1));
  ABSL_ASSERT_OK(sequential_agg.Add(oracle2, pred2));

  AllMetricAggregator sm1;
  ABSL_ASSERT_OK(sm1.Add(oracle1, pred1));
  AllMetricAggregator sm2;
  ABSL_ASSERT_OK(sm2.Add(oracle2, pred2));

  AllMetricAggregator merged_agg;
  merged_agg.Merge(sm1);
  merged_agg.Merge(sm2);

  ABSL_ASSERT_OK_AND_ASSIGN(const auto seq_metrics,
                            sequential_agg.Save("test"));
  ABSL_ASSERT_OK_AND_ASSIGN(const auto merged_metrics, merged_agg.Save("test"));

  EXPECT_THAT(seq_metrics, ::protobuf_matchers::EqualsProto(merged_metrics));
}

TEST(EvaluatorTest, DiffIdenticalSentencesReturnsEmpty) {
  const auto s = MakeSentence({"a", "b", "c"}, {"あ", "い", "う"});
  ABSL_ASSERT_OK_AND_ASSIGN(const std::string diff, Diff(s, s));
  EXPECT_EQ("", diff);
}

TEST(EvaluatorTest, DiffSingleSpanMismatch) {
  const auto oracle = MakeSentence({"a", "b", "c"}, {"あ", "い", "う"});
  const auto predicted = MakeSentence({"a", "bc"}, {"あ", "いー"});
  ABSL_ASSERT_OK_AND_ASSIGN(const std::string diff, Diff(oracle, predicted));
  EXPECT_EQ(
      " surface:a\tpron:あ\n"
      "-surface:b\tpron:い\n"
      "-surface:c\tpron:う\n"
      "+surface:bc\tpron:いー\n",
      diff);
}

TEST(EvaluatorTest, DiffAlignedSpansAvoidsMisalignedCommonTokens) {
  // Both sentences have surface "abac".
  // Oracle:    "ab" | "a" | "c"
  // Predicted: "a"  | "ba"| "c"
  // A line-based LCS would match the two "a" tokens across different surface
  // positions. Surface-aligned diff groups the "aba" span into a single diff.
  const auto oracle = MakeSentence({"ab", "a", "c"}, {"あび", "あ", "し"});
  const auto predicted = MakeSentence({"a", "ba", "c"}, {"あ", "ば", "し"});
  ABSL_ASSERT_OK_AND_ASSIGN(const std::string diff, Diff(oracle, predicted));
  EXPECT_EQ(
      "-surface:ab\tpron:あび\n"
      "-surface:a\tpron:あ\n"
      "+surface:a\tpron:あ\n"
      "+surface:ba\tpron:ば\n"
      " surface:c\tpron:し\n",
      diff);
}

TEST(EvaluatorTest, DiffContextWindowElidesDistantUnchangedSpans) {
  const auto oracle = MakeSentence(
      {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12"},
      {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12"});
  const auto predicted = MakeSentence(
      {"X", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "Y"},
      {"X", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "Y"});
  ABSL_ASSERT_OK_AND_ASSIGN(const std::string diff, Diff(oracle, predicted));
  EXPECT_EQ(
      "-surface:1\tpron:1\n"
      "+surface:X\tpron:X\n"
      " surface:2\tpron:2\n"
      " surface:3\tpron:3\n"
      " surface:4\tpron:4\n"
      " surface:5\tpron:5\n"
      "...\n"
      " surface:8\tpron:8\n"
      " surface:9\tpron:9\n"
      " surface:10\tpron:10\n"
      " surface:11\tpron:11\n"
      "-surface:12\tpron:12\n"
      "+surface:Y\tpron:Y\n",
      diff);
}

}  // namespace evaluation
}  // namespace mecari
