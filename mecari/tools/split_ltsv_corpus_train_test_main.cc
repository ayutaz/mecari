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

// Splits the given Mecari LTSV corpus into train and test sets.

#include <cstddef>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/flags/flag.h"
#include "absl/log/check.h"
#include "absl/random/uniform_int_distribution.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "gloop/base/init_google.h"
#include "mecari/corpus.pb.h"
#include "mecari/io.h"
#include "mecari/proto_util.h"

constexpr char kUsage[] = R"(Example usage:

split_ltsv_corpus_train_test_main \
  --input_path=/tmp/corpus.ltsv \
  --test_ratio=0.1 \
  --train_output_path=/tmp/corpus_train.ltsv \
  --test_output_path=/tmp/corpus_test.ltsv
)";

ABSL_FLAG(std::string, input_path, "/dev/stdin",
          "Mecari LTSV corpus input path.");
ABSL_FLAG(std::string, train_output_path, "",
          "Mecari LTSV corpus training examples output path.");
ABSL_FLAG(std::string, test_output_path, "",
          "Mecari LTSV corpus test examples output path.");
ABSL_FLAG(float, test_ratio, 0.1,
          "The ratio of test examples / total examples.");
ABSL_FLAG(int, random_seed, 1337, "Random seed.");

namespace mecari {

// We use this instead of `std::shuffle` because the output of `std::shuffle` is
// stdlib implementation-defined.
template <class It, class RandGen>
void Shuffle(const It begin, const It end, RandGen* rnd) {
  auto size = std::distance(begin, end);
  for (decltype(size) i = 1; i < size; ++i) {
    std::iter_swap(begin + i,
                   begin + absl::uniform_int_distribution<int>(0, i)(*rnd));
  }
}

absl::Status Run(absl::string_view input_path,
                 absl::string_view train_output_path,
                 absl::string_view test_output_path, float test_ratio,
                 int random_seed) {
  ABSL_ASSIGN_OR_RETURN(auto corpus,
                        io::LoadTrainingCorpusFromFile(input_path));

  std::vector<std::size_t> indices;
  indices.reserve(corpus.sentences_size());
  for (std::size_t i = 0; i < corpus.sentences_size(); ++i)
    indices.push_back(i);
  std::mt19937_64 rand_gen(random_seed);
  Shuffle(indices.begin(), indices.end(), &rand_gen);

  TrainingCorpus test_corpus;
  const auto test_indices =
      absl::MakeConstSpan(indices).subspan(0, indices.size() * test_ratio);

  test_corpus.mutable_sentences()->Reserve(test_indices.size());
  for (auto i : test_indices)
    *test_corpus.add_sentences() = std::move(*corpus.mutable_sentences(i));
  std::vector<std::size_t> to_remove(test_indices.begin(), test_indices.end());
  absl::c_sort(to_remove);
  RemoveAt(corpus.mutable_sentences(), to_remove);

  ABSL_RETURN_IF_ERROR(io::SaveTrainingCorpusAsLTSV(train_output_path, corpus));
  ABSL_RETURN_IF_ERROR(
      io::SaveTrainingCorpusAsLTSV(test_output_path, test_corpus));

  return absl::OkStatus();
}

}  // namespace mecari

int main(int argc, char** argv) {
  InitGoogle(kUsage, &argc, &argv, /*remove_flags=*/true);
  const auto input_path = absl::GetFlag(FLAGS_input_path);
  QCHECK(!input_path.empty()) << "--input_path not specified";
  const auto train_output_path = absl::GetFlag(FLAGS_train_output_path);
  QCHECK(!train_output_path.empty()) << "--train_output_path not specified";
  const auto test_output_path = absl::GetFlag(FLAGS_test_output_path);
  QCHECK(!test_output_path.empty()) << "--test_output_path not specified";
  const float test_ratio = absl::GetFlag(FLAGS_test_ratio);
  const int random_seed = absl::GetFlag(FLAGS_random_seed);

  QCHECK_OK(mecari::Run(input_path, train_output_path, test_output_path,
                        test_ratio, random_seed));
  return 0;
}
