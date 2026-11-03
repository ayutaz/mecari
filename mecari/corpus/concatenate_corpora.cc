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

#include "mecari/corpus/concatenate_corpora.h"

#include <cstddef>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "mecari/corpus.pb.h"
#include "mecari/proto_util.h"

namespace mecari {

absl::Status ConcatenateCorpora(
    std::vector<absl::StatusOr<TrainingCorpus>> corpora,
    TrainingCorpus* corpus) {
  std::size_t total_size = 0;
  for (const auto& result : corpora) {
    ABSL_RETURN_IF_ERROR(result.status());
    total_size += result.value().sentences_size();
  }
  auto& out_sentences = *corpus->mutable_sentences();
  out_sentences.Reserve(out_sentences.size() + total_size);
  for (auto& result : corpora) {
    mecari::ExtractAndAppendElements(result.value().mutable_sentences(),
                                     &out_sentences);
  }
  return absl::OkStatus();
}

void ConcatenateCorpora(std::vector<TrainingCorpus> corpora,
                        TrainingCorpus* corpus) {
  std::size_t total_size = 0;
  for (const auto& result : corpora) total_size += result.sentences_size();
  auto& out_sentences = *corpus->mutable_sentences();
  out_sentences.Reserve(out_sentences.size() + total_size);
  for (auto& result : corpora) {
    mecari::ExtractAndAppendElements(result.mutable_sentences(),
                                     &out_sentences);
  }
}

}  // namespace mecari
