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

// A binary to find annotation-inserted nodes in a corpus.
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/flat_hash_map.h"
#include "absl/flags/flag.h"
#include "absl/log/check.h"
#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/status_macros.h"
#include "absl/strings/str_cat.h"
#include "absl/types/span.h"
#include "gloop/base/init_google.h"
#include "gloop/thread/fiber/fiber-options.h"
#include "gloop/thread/fiber/fiber.h"
#include "gloop/thread/fiber/init-domain.h"
#include "gloop/util/gtl/comparator.h"
#include "google/protobuf/message.h"
#include "mecari/corpus.pb.h"
#include "mecari/corpus_to_ltsv.h"
#include "mecari/importers/resegment_corpus.h"
#include "mecari/io.h"
#include "mecari/japanese_analyzer_file_loader.h"

ABSL_FLAG(std::string, model, "", "model file");
ABSL_FLAG(std::string, input, "/dev/stdin", "Input sentences (1 per line)");
ABSL_FLAG(std::string, output, "/dev/stdout", "Analysis output");
ABSL_FLAG(
    bool, normalize_input, false,
    "Whether to normalize the input (mecari::japanese_util::NormalizeInput).");
ABSL_FLAG(bool, resegment_input, true, "Whether to re-segment the input.");

namespace mecari {
namespace {

struct Config {
  std::string input_path;
  std::string output_path;
  bool normalize_input;
  bool resegment_input;
};

template <typename NodeT>
Token NodeToToken(const NodeT* node) {
  Token result;
  result.set_surface(node->surface());
  auto& pron_parts = *result.mutable_pron_parts();
  pron_parts.Reserve(node->subnodes.size());
  for (const auto& subnode : node->subnodes) {
    auto& part = *pron_parts.Add();
    part.set_pron(subnode.pron());
    part.mutable_lex_accent_type()->Reserve(subnode.lex_accent_type().size());
    for (std::uint8_t lex_accent : subnode.lex_accent_type())
      part.add_lex_accent_type(lex_accent);
  }
  return result;
}

TextDictionary CountAndRemoveDuplicates(absl::Span<const Token> tokens) {
  TextDictionary result;
  if (tokens.empty()) return result;
  absl::flat_hash_map<std::string, std::size_t> token_counts_map;
  for (const auto& token : tokens)
    ++token_counts_map[token.SerializeAsString()];

  std::vector<std::pair<std::string, std::size_t>> tokens_counts;
  tokens_counts.reserve(token_counts_map.size());
  absl::c_move(tokens_counts, std::back_inserter(tokens_counts));
  absl::c_sort(tokens_counts, gtl::OrderBySecondGreater());
  for (const auto& [serialized_token, count] : token_counts_map) {
    auto& token = *result.add_entries();
    CHECK(token.ParseFromString(serialized_token));
    if (count > 1) token.set_summary(absl::StrCat("count=", count));
  }
  return result;
}

template <typename AnalyzerT>
absl::Status Run(const AnalyzerT& analyzer, const Config& config) {
  using Lattice = typename AnalyzerT::lattice_type;
  using Node = typename Lattice::value_type;

  ABSL_ASSIGN_OR_RETURN(TrainingCorpus input_corpus,
                        io::LoadTrainingCorpusFromFile(config.input_path));
  if (config.resegment_input) {
    TrainingCorpus resegmented_corpus, resegment_errors;
    ABSL_RETURN_IF_ERROR(import::ResegmentCorpus(
        analyzer, input_corpus, "", &resegmented_corpus, &resegment_errors));
    if (!resegment_errors.sentences().empty()) {
      return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
             << "Failed to re-segment " << resegment_errors.sentences_size()
             << " sentences:\n"
             << mecari::ToLTSV(resegment_errors)
                    .value_or(google::protobuf::Utf8Format(resegment_errors));
    }
    input_corpus = resegmented_corpus;
  }
  std::vector<Token> tokens;
  Lattice lattice;
  lattice.set_annotation_mismatch_allowed(false);
  for (const auto& sentence : input_corpus.sentences()) {
    ABSL_ASSIGN_OR_RETURN(
        const auto path,
        analyzer.Analyze(sentence, &lattice, /*diagnostics=*/nullptr));
    if (path.empty()) {
      return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
             << "Failed to analyze sentence:\n"
             << mecari::ToLTSV(sentence).value_or(
                    google::protobuf::Utf8Format(sentence));
    }
    for (const auto* node : path) {
      if (node->has_attribute(Node::ANNOTATION_INSERTED))
        tokens.push_back(NodeToToken(node));
    }
  }

  return io::SaveTextDictionaryAsLTSV(config.output_path,
                                      CountAndRemoveDuplicates(tokens));
}

}  // namespace
}  // namespace mecari

int main(int argc, char* argv[]) {
  InitGoogle(argv[0], &argc, &argv, /*remove_flags=*/true);

  std::string input_path = absl::GetFlag(FLAGS_input);
  QCHECK(!input_path.empty()) << "--input is required";
  std::string output_path = absl::GetFlag(FLAGS_output);
  QCHECK(!output_path.empty()) << "--output is required";

  mecari::Config config = {input_path, output_path,
                           absl::GetFlag(FLAGS_normalize_input),
                           absl::GetFlag(FLAGS_resegment_input)};

  thread::TreeOptions tree_options;
  tree_options.set_max_cpu_slots(thread::DefaultDomain()->max_concurrency());
  thread::NewTree(tree_options, [&]() {
    CHECK_OK(mecari::LoadJapaneseAnalyzer(
        absl::GetFlag(FLAGS_model),
        [&](auto analyzer) { return mecari::Run(analyzer, config); }));
  })->Join();
  return 0;
}
