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

// Produces a corpus of single tokens with the most likely mozc prons
// where they are different from pron of these tokens in the given corpus.

#include <cstddef>
#include <iostream>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "absl/base/log_severity.h"
#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "absl/flags/flag.h"
#include "absl/log/check.h"
#include "absl/log/globals.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "gloop/base/init_google.h"
#include "gloop/base/sysinfo.h"
#include "gloop/thread/fiber/contrib/bounded_bundle/bounded_bundle.h"
#include "gloop/thread/fiber/fiber-options.h"
#include "gloop/thread/fiber/fiber.h"
#include "gloop/thread/fiber/init-domain.h"
#include "mecari/corpus.pb.h"
#include "mecari/filesystem.h"
#include "mecari/fuzzy_pron/japanese_fuzzy_pron_match.h"
#include "mecari/io.h"
#include "mecari/japanese_analyzer_file_loader.h"
#include "mecari/japanese_lattice_populator.h"
#include "mecari/japanese_util.h"

ABSL_FLAG(std::string, model, "", "base model file.");
ABSL_FLAG(std::string, input, "", "input corpus");
ABSL_FLAG(std::string, output, "", "output corpus");

namespace mecari {
namespace {

std::string ConcatTokenProns(const Token& token) {
  std::size_t len = 0;
  for (const auto& part : token.pron_parts()) len += part.pron().size();
  std::string result;
  result.reserve(len);
  for (const auto& part : token.pron_parts()) result.append(part.pron());
  return result;
}

std::optional<absl::string_view> GetOverride(absl::string_view surface) {
  static const auto* const kOverrides =
      new absl::flat_hash_map<absl::string_view, absl::string_view>{
          {"0", "ぜろ"},
          {"〇", "ぜろ"},
          {"Forbes", "ふぉーぶす"},
      };
  const auto it = kOverrides->find(surface);
  if (it == kOverrides->end()) return std::nullopt;
  return it->second;
}

// Get the best mozc pron for each surface:
template <typename AnalyzerT>
void PopulateMozcProns(
    const AnalyzerT& analyzer,
    absl::flat_hash_map<std::string, std::string>* surface_mozc_prons) {
  using LatticeT = typename AnalyzerT::lattice_type;
  using NodeT = typename LatticeT::value_type;
  thread::BoundedBundle bundle(NumCPUs());
  for (auto& it : *surface_mozc_prons) {
    bundle.Add([&analyzer, &it]() {
      auto& [surface, result] = it;
      if (IsJapaneseLseqCandidate(surface)) return;
      if (const std::optional<absl::string_view> override =
              GetOverride(surface);
          override.has_value()) {
        result.assign(override->data(), override->size());
        return;
      }
      AnnotatedSentence input;
      Token& token = *input.add_tokens();
      token.set_surface(surface);
      token.set_token_type(Token::TOKEN);
      LatticeT lattice;
      absl::StatusOr<std::vector<NodeT*>> best_path_statusor =
          analyzer.Analyze(input, &lattice, /*diagnostics=*/nullptr);
      CHECK_OK(best_path_statusor);
      const std::vector<NodeT*> best_path = *std::move(best_path_statusor);
      if (best_path.empty()) return;
      CHECK_EQ(best_path.size(), 1);
      std::string pron =
          absl::StrJoin(best_path[0]->subnodes, "",
                        [](std::string* out, const auto& subnode) {
                          absl::StrAppend(out, subnode.pron());
                        });
      if (!pron.empty() && japanese_util::IsValidPron(pron))
        result = std::move(pron);
    });
  }
  bundle.JoinAll();
}

template <typename AnalyzerT>
absl::Status Run(const AnalyzerT& analyzer) {
  const std::string input_path = absl::GetFlag(FLAGS_input);
  if (input_path.empty())
    return absl::InvalidArgumentError("--input is required");
  const std::string output_path = absl::GetFlag(FLAGS_output);
  if (output_path.empty())
    return absl::InvalidArgumentError("--output is required");

  ABSL_ASSIGN_OR_RETURN(TrainingCorpus input_corpus,
                        io::LoadTrainingCorpusFromFile(input_path));

  absl::flat_hash_map<std::string, std::string> mozc_prons;
  for (const auto& sentence : input_corpus.sentences()) {
    if (sentence.tokens_size() == 1) continue;
    for (const auto& token : sentence.tokens()) mozc_prons[token.surface()];
  }
  PopulateMozcProns(analyzer, &mozc_prons);

  TrainingCorpus output_corpus;
  for (const auto& sentence : input_corpus.sentences()) {
    if (sentence.tokens_size() == 1) continue;
    for (const auto& token : sentence.tokens()) {
      std::string& mozc_pron = mozc_prons[token.surface()];
      if (mozc_pron.empty()) continue;  // invalid or already added
      if (FuzzyPronMatch(ConcatTokenProns(token), mozc_pron) != 0) continue;
      auto& out_token = *output_corpus.add_sentences()->add_tokens();
      out_token.set_surface(token.surface());
      out_token.add_pron_parts()->set_pron(std::move(mozc_pron));
      out_token.set_eos(true);
      mozc_pron = "";  // prevents duplicate examples
    }
  }

  LOG(INFO) << filesystem::Basename(input_path) << ": "
            << output_corpus.sentences_size() << " compound counterexamples ";
  if (absl::StderrThreshold() > absl::LogSeverityAtLeast::kInfo) {
    std::cerr << filesystem::Basename(input_path) << ": added "
              << output_corpus.sentences_size() << " compound counterexamples"
              << std::endl;
  }

  return io::SaveTrainingCorpusAsLTSV(output_path, output_corpus);
}

}  // namespace
}  // namespace mecari

int main(int argc, char* argv[]) {
  InitGoogle(argv[0], &argc, &argv, /*remove_flags=*/true);
  thread::TreeOptions tree_options;
  tree_options.set_max_cpu_slots(thread::DefaultDomain()->max_concurrency());
  thread::NewTree(tree_options, []() {
    CHECK_OK(mecari::LoadJapaneseAnalyzer(
        absl::GetFlag(FLAGS_model),
        [](auto analyzer) { return mecari::Run(analyzer); }));
  })->Join();
  return 0;
}
