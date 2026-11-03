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

#ifndef MECARI_EVALUATOR_H_
#define MECARI_EVALUATOR_H_

#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"
#include "subako_nlp/structured_perceptron/evaluation.pb.h"
#include "subako_nlp/structured_perceptron/metric_aggregator.h"

namespace mecari {
namespace evaluation {

enum EvaluationType {
  SEGMENTATION = 0,              // word segmentation
  SEGMENTATION_PRON = 1,         // word segmentation and per segmentation pron.
  SEGMENTATION_PRON_ACCENT = 2,  // +pitch and accent labeling
  PRON_1GRAM = 3,                // Pron (character unigram precision/recall)
  PRON_2GRAM = 4,                // Pron (character bi-gram precision/recall)
  PRON_3GRAM = 5,                // Pron (character tri-gram precision/recall)
  PRON_4GRAM = 6,                // Pron (character four-gram precision/recall)
  EVALUATION_TYPE_SIZE = 7,
};

class AllMetricAggregator {
 public:
  explicit AllMetricAggregator(bool ignore_accents = false);
  ~AllMetricAggregator();

  absl::Status Add(const AnnotatedSentence& oracle,
                   const AnnotatedSentence& predicted);
  void Merge(const AllMetricAggregator& other);

  absl::StatusOr<subako_nlp::evaluation::Metrics> Save(
      absl::string_view prefix) const;

 private:
  bool ignore_accents_;
  std::vector<subako_nlp::evaluation::MetricAggregator> aggregators_;
};

// Evaluates `predicted` and `oracle` sentences and returns
// per-instance ConfusionMatrix. Specify the evaluation type as `type`.
absl::StatusOr<subako_nlp::evaluation::ConfusionMatrix> Evaluate(
    const AnnotatedSentence& oracle, const AnnotatedSentence& predicted,
    EvaluationType type = SEGMENTATION_PRON);

// Aggregates and report all types of metrics between
// oracle and predicted corpra. The number of sentences in these corpus
// must be the same. `prefix` is added to all names in the metric.
absl::StatusOr<subako_nlp::evaluation::Metrics> Evaluate(
    const TrainingCorpus& oracle, const TrainingCorpus& predicted,
    bool ignore_accents = false, absl::string_view prefix = "");

// Returns Unix diff-ish representation.
absl::StatusOr<std::string> Diff(const AnnotatedSentence& oracle,
                                 const AnnotatedSentence& predicted,
                                 bool ignore_accents = false);

// Returns Unix diff-ish representation.
absl::StatusOr<std::string> Diff(const TrainingCorpus& oracle,
                                 const TrainingCorpus& predicted,
                                 bool ignore_accents = false,
                                 bool shuffle_diffs = false);

// Returns a corpus consisting of oracle sentences that differ from the
// predicted sentences.
absl::StatusOr<TrainingCorpus> MispredictedOracleSentences(
    const TrainingCorpus& oracle, const TrainingCorpus& predicted,
    bool ignore_accents = false);

}  // namespace evaluation
}  // namespace mecari
#endif  // MECARI_EVALUATOR_H_
