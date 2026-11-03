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

#ifndef MECARI_CORPUS_CONCATENATE_CORPORA_H_
#define MECARI_CORPUS_CONCATENATE_CORPORA_H_

#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "mecari/corpus.pb.h"

namespace mecari {

// Adds sentences from the given `corpora` to `corpus`.
void ConcatenateCorpora(std::vector<TrainingCorpus> corpora,
                        TrainingCorpus* corpus);

// Adds sentences from the given `corpora` to `corpus`.
// If any element of `corpora` contains an error, returns that error.
absl::Status ConcatenateCorpora(
    std::vector<absl::StatusOr<TrainingCorpus>> corpora,
    TrainingCorpus* corpus);

}  // namespace mecari

#endif  // MECARI_CORPUS_CONCATENATE_CORPORA_H_
