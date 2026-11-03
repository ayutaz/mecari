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

#ifndef MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_TOOLS_TRAIN_AND_EVAL_H_
#define MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_TOOLS_TRAIN_AND_EVAL_H_

#include <string>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "mecari/foreign_script/foreign_to_kana/foreign_to_kana_model_data.lite.fbs.h"
#include "subako_nlp/structured_perceptron/trainer/quantize_weights.h"

namespace mecari::foreign_to_kana::tools {

struct Example {
  std::string surface;
  std::string romaji;
};

struct EvalError {
  std::string surface;
  std::string expected_romaji;
  std::string predicted_romaji;
};

struct TrainingResult {
  flatbuffers::Offset<ForeignToKanaModelData> model;
  std::string metrics;
  std::vector<EvalError> train_errors;
  std::vector<EvalError> test_errors;
};

struct TrainingOptions {
  float arow = 3.6f;
  float fobos = 0.04f;
  float margin_bonus = 0.25f;

  // The ratio of the number of weights to keep in the pruned model.
  float prune_keep_ratio = 0.75f;
  subako_nlp::quantization::QuantizationType quantization =
      subako_nlp::quantization::QuantizationType::FIXED8;
};

struct TokenAlignmentWithProbability {
  std::string graphemes;
  std::string romaji;
  double probability;
};

struct AlignmentWithEmissions {
  std::vector<TokenAlignmentWithProbability> tokens;
  std::string graphemes;
  std::string romaji;
};

absl::StatusOr<AlignmentWithEmissions> ParseAlignmentWithProbabilities(
    absl::string_view alignment_str);

absl::flat_hash_map<std::string,
                    absl::flat_hash_set<std::pair<std::string, float>>>
BuildVocabulary(absl::Span<const AlignmentWithEmissions> alignments,
                float threshold);

absl::StatusOr<TrainingResult> RunTrainingAndEval(
    flatbuffers::FlatBufferBuilder& fbb,
    const absl::flat_hash_map<
        std::string, absl::flat_hash_set<std::pair<std::string, float>>>& vocab,
    absl::Span<const Example> train_pairs, absl::Span<const Example> test_pairs,
    const TrainingOptions& options = {});

}  // namespace mecari::foreign_to_kana::tools

#endif  // MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_TOOLS_TRAIN_AND_EVAL_H_
