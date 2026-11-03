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

#include <iostream>
#include <ostream>
#include <string>

#include "absl/flags/flag.h"
#include "absl/log/check.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "gloop/base/init_google.h"
#include "mecari/corpus.pb.h"
#include "mecari/evaluator.h"
#include "mecari/filesystem.h"
#include "mecari/io.h"
#include "subako_nlp/structured_perceptron/metric.h"

ABSL_FLAG(std::string, oracle, "", "oracle corpus");
ABSL_FLAG(std::string, predicted, "", "predicted corpus");
ABSL_FLAG(std::string, diffs_path, "",
          "If given, save diffs to the given path");
ABSL_FLAG(std::string, error_sentences_output_path, "",
          "writes oracle sentences with errors to this file as LTSV");
ABSL_FLAG(
    bool, ignore_accent, false,
    "Ignore lexical and non-lexical pitch accents when producing the diff");

namespace mecari {
namespace {

absl::Status Run() {
  TrainingCorpus oracle, predicted;
  ABSL_RETURN_IF_ERROR(
      io::LoadTrainingCorpusFromFile(absl::GetFlag(FLAGS_oracle), &oracle));
  ABSL_RETURN_IF_ERROR(io::LoadTrainingCorpusFromFile(
      absl::GetFlag(FLAGS_predicted), &predicted));
  QCHECK_EQ(oracle.sentences_size(), predicted.sentences_size());

  ABSL_ASSIGN_OR_RETURN(const auto metrics,
                        evaluation::Evaluate(oracle, predicted));
  std::cout << subako_nlp::evaluation::MetricsToTSV(metrics);

  const bool ignore_accent = absl::GetFlag(FLAGS_ignore_accent);
  const std::string error_sentences_output_path =
      absl::GetFlag(FLAGS_error_sentences_output_path);

  const std::string diffs_path = absl::GetFlag(FLAGS_diffs_path);
  if (!diffs_path.empty()) {
    ABSL_ASSIGN_OR_RETURN(const std::string diff,
                          evaluation::Diff(oracle, predicted, ignore_accent));
    ABSL_RETURN_IF_ERROR(mecari::filesystem::SetContents(diffs_path, diff));
  }

  if (!error_sentences_output_path.empty()) {
    ABSL_ASSIGN_OR_RETURN(const TrainingCorpus mispredicted,
                          evaluation::MispredictedOracleSentences(
                              oracle, predicted, ignore_accent));
    ABSL_RETURN_IF_ERROR(io::SaveTrainingCorpusAsLTSV(
        error_sentences_output_path, mispredicted));
    std::cerr << "Mis-predicted oracle sentences saved to:\n"
              << error_sentences_output_path << std::endl;
  }
  return absl::OkStatus();
}

}  // namespace
}  // namespace mecari

int main(int argc, char* argv[]) {
  InitGoogle(argv[0], &argc, &argv, true);
  CHECK_OK(mecari::Run());
  return 0;
}
