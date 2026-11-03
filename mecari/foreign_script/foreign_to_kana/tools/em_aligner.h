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

#ifndef MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_TOOLS_EM_ALIGNER_H_
#define MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_TOOLS_EM_ALIGNER_H_

#include <string>
#include <utility>
#include <vector>

#include "absl/container/btree_map.h"
#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"

namespace mecari::foreign_to_kana {

struct TrainingPair {
  std::string surface;
  std::string hiragana;
};

class EMAligner {
 public:
  using Alignment = std::vector<std::pair<std::string, std::string>>;
  using EmissionTable =
      absl::btree_map<std::string, absl::btree_map<std::string, double>>;

  EMAligner(int max_grapheme_span, int max_romaji_span, int iterations,
            double length_penalty = 0.0, int diagonal_band = -1,
            double supervised_token_weight = 50.0)
      : max_grapheme_span_(max_grapheme_span),
        max_romaji_span_(max_romaji_span),
        iterations_(iterations),
        length_penalty_(length_penalty),
        diagonal_band_(diagonal_band >= 0
                           ? diagonal_band
                           : max_grapheme_span + max_romaji_span),
        supervised_token_weight_(supervised_token_weight) {}

  absl::Status Train(absl::Span<const TrainingPair> input);
  absl::Status LoadSupervisedAlignments(absl::string_view path);
  absl::StatusOr<EMAligner::Alignment> Align(absl::string_view surface,
                                             absl::string_view hiragana) const;
  double GetLogProb(absl::string_view surface, absl::string_view reading) const;

 private:
  struct Token {
    std::string surface;
    std::string reading;
    int surface_begin;
    int surface_end;
    const Token* prev = nullptr;
    double sum_logprob = 0.0;
    double logprob = 0.0;
    double alpha = 0.0;
    double beta = 0.0;
  };

  double RunEStep(absl::Span<const absl::string_view> graphemes,
                  absl::string_view romaji, Alignment* viterbi_alignment,
                  EmissionTable* soft_freq) const;
  void RunMStep();

  int max_grapheme_span_;
  int max_romaji_span_;
  int iterations_;
  double length_penalty_;
  int diagonal_band_;
  double supervised_token_weight_;

  EmissionTable soft_freq_;
  EmissionTable logprob_;
  static constexpr double kDefaultCost = -11.512925464970229;  // log(1e-5)

  absl::flat_hash_map<std::string, Alignment> supervised_alignments_;
  absl::flat_hash_map<std::string, absl::flat_hash_set<std::string>>
      supervised_token_readings_;
};

}  // namespace mecari::foreign_to_kana

#endif  // MECARI_FOREIGN_SCRIPT_FOREIGN_TO_KANA_TOOLS_EM_ALIGNER_H_
