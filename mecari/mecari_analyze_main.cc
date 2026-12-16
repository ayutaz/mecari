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

#include <atomic>
#include <cstddef>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/flags/flag.h"
#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/match.h"
#include "gloop/base/init_google.h"
#include "gloop/base/sysinfo.h"
#include "gloop/thread/fiber/channel.h"
#include "gloop/thread/fiber/contrib/bounded_bundle/bounded_bundle.h"
#include "gloop/thread/fiber/fiber-options.h"
#include "gloop/thread/fiber/fiber.h"
#include "gloop/thread/fiber/init-domain.h"
#include "gloop/util/gtl/value_or_die.h"
#include "mecari/corpus.pb.h"
#include "mecari/corpus_format_flag.h"
#include "mecari/corpus_to_ltsv.h"
#include "mecari/detokenizer.h"
#include "mecari/filesystem.h"
#include "mecari/input_normalization.h"
#include "mecari/io.h"
#include "mecari/japanese_analyzer_file_loader.h"
#include "mecari/japanese_mcorpus_format.h"
#include "mecari/japanese_nodes_to_sentence.h"
#include "mecari/keihan/two_stage_analyzer.h"
#include "mecari/pitch_accent/japanese_accent_label.h"

ABSL_FLAG(std::string, model, "", "model file");
ABSL_FLAG(std::string, input, "/dev/stdin", "Input corpus");
ABSL_FLAG(std::string, input_format, "detect",
          "\"plain\" or \"corpus\". Plain format is 1 sentence per line. For "
          "corpus, only the surface is used (pron annotations are ignored)");
ABSL_FLAG(std::string, output, "/dev/stdout", "Analysis output");
ABSL_FLAG(std::string, output_format, "", "Output format: ltsv or mcorpus.");

ABSL_FLAG(bool, normalize_input, true,
          "Whether to normalize the input (mecari::NormalizeText).");
ABSL_FLAG(bool, predict_accents, true, "Whether to predict pitch accents.");
ABSL_FLAG(bool, apply_markup_constraints, false,
          "Whether to apply the constraints specified in the markup. For use "
          "with --input_format=corpus");
ABSL_FLAG(bool, ignore_markup_pitch_accent, false,
          "Ignores pitch accents provided in the markup. For use with "
          "--apply_markup_constraints=true.");
ABSL_FLAG(std::optional<bool>, output_keihan_fields, std::nullopt,
          "Whether to add the Keihan-type columns low_onset and pitch (H/L per "
          "mora) to LTSV output: --output_keihan_fields=true|false (the "
          "value is required). Unset: true for Keihan-type analysis (--keihan, "
          "--keihan_mode, --keihan_accent_model) and Keihan-type models, false "
          "otherwise. The pitch always follows the Keihan-type rule (no "
          "Tokyo-type initial rise).");
ABSL_FLAG(bool, keihan, false,
          "Keihan-type (京阪式) analysis: --model (a Tokyo-type pitch-accent "
          "model, such as the public model) decides the segmentation and the "
          "pronunciations, and its accents are converted to Keihan-type ones "
          "(see --keihan_mode; without --keihan_accent_model, the learned "
          "converter). Implies --output_keihan_fields unless set. Not with "
          "--apply_markup_constraints or --predict_accents=false. "
          "--keihan_mode and --keihan_accent_model imply it and take "
          "precedence: with either, the analysis is Keihan-type even with "
          "--keihan=false.");
ABSL_FLAG(
    std::string, keihan_mode, "",
    "How Keihan-type accents are made (implies --keihan): \"converter\" "
    "(the learned Tokyo-to-Keihan converter on --model's accents; the "
    "default without --keihan_accent_model), \"two_stage\" (the "
    "Keihan-type model of --keihan_accent_model, falling back to the "
    "converter; the default with it) or \"rules\" (the B2 rule table, for "
    "comparison).");
ABSL_FLAG(
    std::string, keihan_accent_model, "",
    "Keihan-type accent model for two-stage analysis (--keihan_mode="
    "two_stage, implied): --model (a Tokyo-type pitch-accent model) "
    "decides the segmentation and the pronunciations, and this model the "
    "accents. Sentences where it cannot keep them get accents converted "
    "from the accents of --model by the learned converter; they and their "
    "count are logged as warnings (shown on stderr with "
    "--stderrthreshold=1). Implies --output_keihan_fields unless set. Not "
    "with --apply_markup_constraints or --predict_accents=false.");

namespace mecari {
namespace {

using ::mecari::filesystem::NewReadableFile;
using ::mecari::filesystem::NewWritableFile;

struct Config {
  std::string input_path;
  std::string output_path;
  bool normalize_input;
  bool predict_accents;
  bool apply_markup_constraints;
  bool ignore_markup_pitch_accent;
  CorpusFormat output_format;
  std::optional<bool> output_keihan_fields;
};

// Whether the model of `analyzer` is Keihan-type.
template <typename AnalyzerT>
bool IsKeihanModel(const AnalyzerT& analyzer) {
  if constexpr (requires { analyzer.accent_feature_extractor(); }) {
    return analyzer.accent_feature_extractor() != nullptr &&
           analyzer.accent_feature_extractor()->accent_system() ==
               AccentSystem::kKeihan;
  } else {
    return false;
  }
}

struct Result {
  size_t index;
  absl::StatusOr<AnnotatedSentence> sentence;
};

constexpr size_t kChannelCapacity = 1000;

template <typename AnalyzerT>
absl::StatusOr<AnnotatedSentence> ProcessLine(const AnalyzerT& analyzer,
                                              const Config& config,
                                              std::string line) {
  typename AnalyzerT::lattice_type lattice;
  if (config.normalize_input) {
    ABSL_ASSIGN_OR_RETURN(line, NormalizeAndRewrite(line));
  }
  AnnotatedSentence sentence;
  ABSL_ASSIGN_OR_RETURN(
      const auto nodes,
      analyzer.Analyze(line, &lattice, /*diagnostics=*/nullptr));
  if (config.predict_accents) {
    ABSL_RETURN_IF_ERROR(
        analyzer.PredictAccents(&lattice, nodes, /*diagnostics=*/nullptr));
  }
  ABSL_RETURN_IF_ERROR(
      PopulateAnalyzerResult(lattice.text(), nodes, &sentence));
  return sentence;
}

AnnotatedSentence NormalizeSentence(const AnnotatedSentence& sentence) {
  AnnotatedSentence result;
  result.mutable_tokens()->Reserve(sentence.tokens_size());
  for (const auto& original_token : sentence.tokens()) {
    auto* token = result.add_tokens();
    *token = original_token;
    token->set_surface(gtl::ValueOrDie(NormalizeAndRewrite(token->surface())));
  }
  return result;
}

void RemoveAccentMarkup(AnnotatedSentence* sentence) {
  for (auto& token : *sentence->mutable_tokens())
    for (auto& pron_part : *token.mutable_pron_parts())
      pron_part.clear_accent();
}

template <typename AnalyzerT>
absl::StatusOr<AnnotatedSentence> ProcessLineWithMarkupConstraints(
    const AnalyzerT& analyzer, const Config& config,
    const AnnotatedSentence& input) {
  typename AnalyzerT::lattice_type lattice;
  std::vector<typename AnalyzerT::NodeT*> nodes;
  if (!config.normalize_input && !config.ignore_markup_pitch_accent) {
    ABSL_ASSIGN_OR_RETURN(
        nodes, analyzer.Analyze(input, &lattice, /*diagnostics=*/nullptr));
  } else {
    AnnotatedSentence transformed_input = NormalizeSentence(input);
    if (config.ignore_markup_pitch_accent)
      RemoveAccentMarkup(&transformed_input);
    ABSL_ASSIGN_OR_RETURN(nodes, analyzer.Analyze(transformed_input, &lattice,
                                                  /*diagnostics=*/nullptr));
  }
  if (config.predict_accents) {
    ABSL_RETURN_IF_ERROR(
        analyzer.PredictAccents(&lattice, nodes, /*diagnostics=*/nullptr));
  }
  AnnotatedSentence output;
  ABSL_RETURN_IF_ERROR(PopulateAnalyzerResult(
      lattice.text(), nodes, &output,
      /*use_oracle_accent=*/!config.ignore_markup_pitch_accent));
  return output;
}

absl::Status WriteSentence(const AnnotatedSentence& sentence,
                           const Config& config, bool keihan_fields,
                           filesystem::WritableFile* output) {
  switch (config.output_format) {
    case CorpusFormat::LTSV: {
      if (keihan_fields) {
        ABSL_ASSIGN_OR_RETURN(std::string ltsv,
                              ToLTSV(sentence, kLTSVCorpusSentenceFlags |
                                                   LTSV_OUTPUT_KEIHAN_FIELDS));
        output->WriteString(ltsv);
        output->WriteString("\n");
        break;
      }
      for (const auto& token : sentence.tokens()) {
        ABSL_ASSIGN_OR_RETURN(std::string ltsv,
                              ToLTSV(token, kLTSVCorpusSentenceFlags));
        output->WriteLine(ltsv);
      }
      output->WriteString("\n");
    } break;
    case CorpusFormat::MCORPUS: {
      std::ostringstream out;
      ABSL_RETURN_IF_ERROR(SerializeMcorpusLine(sentence, &out));
      output->WriteString(out.str());
    } break;
  }
  return absl::OkStatus();
}

// Analyzes each non-empty line of the input with `process_line(line, index)`
// (returning `absl::StatusOr<AnnotatedSentence>`) and writes the results in
// order.
template <typename ProcessLineFn>
absl::Status ProcessPlainText(const Config& config, bool keihan_fields,
                              ProcessLineFn process_line) {
  auto input = NewReadableFile(config.input_path);
  auto output = NewWritableFile(config.output_path);
  CHECK_OK(input->status());
  CHECK_OK(output->status());
  {
    thread::TreeOptions tree_options;
    tree_options.set_max_cpu_slots(thread::DefaultDomain()->max_concurrency());
    thread::NewTree(tree_options, [&]() {
      thread::Channel<Result> results_channel(kChannelCapacity);

      thread::Fiber consumer([&]() {
        absl::flat_hash_map<size_t, absl::StatusOr<AnnotatedSentence>> buffer;
        size_t next_expected_index = 0;
        Result res;
        while (results_channel.reader()->Read(&res)) {
          buffer[res.index] = std::move(res.sentence);
          decltype(buffer.begin()) it;
          while ((it = buffer.find(next_expected_index)) != buffer.end()) {
            const absl::StatusOr<AnnotatedSentence>& result = it->second;
            CHECK_OK(result.status());
            CHECK_OK(
                WriteSentence(*result, config, keihan_fields, output.get()));
            buffer.erase(it);
            ++next_expected_index;
          }
        }
      });

      thread::BoundedBundle tasks(NumCPUs());
      std::string line;
      size_t current_index = 0;
      while (input->ReadLine(&line)) {
        if (line.empty()) continue;
        size_t index = current_index++;
        tasks.Add([&process_line, line = std::move(line), &results_channel,
                   index]() mutable {
          results_channel.writer()->Write(
              {index, process_line(std::move(line), index)});
        });
      }
      tasks.JoinAll();
      results_channel.writer()->Close();
      consumer.Join();
    })->Join();
  }
  return absl::OkStatus();
}

template <typename AnalyzerT>
absl::Status ProcessPlainText(const AnalyzerT& analyzer, const Config& config) {
  return ProcessPlainText(
      config, config.output_keihan_fields.value_or(IsKeihanModel(analyzer)),
      [&analyzer, &config](std::string line, size_t /*index*/) {
        return ProcessLine(analyzer, config, std::move(line));
      });
}

// Analyzes each sentence of the input corpus with
// `process_sentence(sentence, index)` (returning
// `absl::StatusOr<AnnotatedSentence>`) and writes the results in order.
template <typename ProcessSentenceFn>
absl::Status ProcessCorpus(const Config& config, bool keihan_fields,
                           ProcessSentenceFn process_sentence) {
  TrainingCorpus corpus;
  // TODO: The input file(s) should be streamed in.
  CHECK_OK(io::LoadTrainingCorpusFromFile(config.input_path, &corpus));
  auto output = NewWritableFile(config.output_path);
  {
    thread::TreeOptions tree_options;
    tree_options.set_max_cpu_slots(thread::DefaultDomain()->max_concurrency());
    thread::NewTree(tree_options, [&]() {
      thread::Channel<Result> results_channel(kChannelCapacity);

      thread::Fiber consumer([&]() {
        absl::flat_hash_map<size_t, absl::StatusOr<AnnotatedSentence>> buffer;
        size_t next_expected_index = 0;
        Result res;
        while (results_channel.reader()->Read(&res)) {
          buffer[res.index] = std::move(res.sentence);
          decltype(buffer.begin()) it;
          while ((it = buffer.find(next_expected_index)) != buffer.end()) {
            const absl::StatusOr<AnnotatedSentence>& result = it->second;
            CHECK_OK(result.status());
            CHECK_OK(
                WriteSentence(*result, config, keihan_fields, output.get()));
            buffer.erase(it);
            ++next_expected_index;
          }
        }
      });

      thread::BoundedBundle tasks(NumCPUs());
      size_t current_index = 0;
      for (const auto& input_sentence : corpus.sentences()) {
        size_t index = current_index++;
        tasks.Add(
            [&process_sentence, &input_sentence, &results_channel, index] {
              results_channel.writer()->Write(
                  {index, process_sentence(input_sentence, index)});
            });
      }
      tasks.JoinAll();
      results_channel.writer()->Close();
      consumer.Join();
    })->Join();
  }
  return absl::OkStatus();
}

template <typename AnalyzerT>
absl::Status ProcessCorpus(const AnalyzerT& analyzer, const Config& config) {
  return ProcessCorpus(
      config, config.output_keihan_fields.value_or(IsKeihanModel(analyzer)),
      [&analyzer, &config](const AnnotatedSentence& input_sentence,
                           size_t /*index*/) {
        if (config.apply_markup_constraints) {
          return ProcessLineWithMarkupConstraints(analyzer, config,
                                                  input_sentence);
        }
        return ProcessLine(analyzer, config, Detokenize(input_sentence));
      });
}

// Two-stage analysis (`--keihan_accent_model`): `stage1` (--model) gives the
// segmentation and pronunciations, `stage2` the Keihan-type accents.
template <typename Stage1T, typename Stage2T>
absl::Status ProcessTwoStage(const Stage1T& stage1, const Stage2T& stage2,
                             const Config& config, bool input_is_plain) {
  ABSL_RETURN_IF_ERROR(ValidateTwoStageModels(stage1, stage2));
  if constexpr (PitchAccentAnalyzer<Stage1T> && PitchAccentAnalyzer<Stage2T>) {
    const TwoStageOptions options{.normalize_input = config.normalize_input};
    std::atomic<size_t> num_sentences = 0;
    std::atomic<size_t> num_fell_back = 0;
    const auto analyze =
        [&](absl::string_view text,
            size_t index) -> absl::StatusOr<AnnotatedSentence> {
      ABSL_ASSIGN_OR_RETURN(TwoStageResult result,
                            AnalyzeTwoStage(stage1, stage2, text, options));
      ++num_sentences;
      if (result.fell_back) {
        ++num_fell_back;
        LOG(WARNING) << "Two-stage: sentence " << index + 1
                     << " fell back to converter accents: "
                     << result.fallback_reason;
      }
      return std::move(result.sentence);
    };
    const bool keihan_fields = config.output_keihan_fields.value_or(true);
    if (input_is_plain) {
      ABSL_RETURN_IF_ERROR(ProcessPlainText(
          config, keihan_fields, [&](std::string line, size_t index) {
            return analyze(line, index);
          }));
    } else {
      ABSL_RETURN_IF_ERROR(
          ProcessCorpus(config, keihan_fields,
                        [&](const AnnotatedSentence& sentence, size_t index) {
                          return analyze(Detokenize(sentence), index);
                        }));
    }
    LOG(WARNING) << "Two-stage: " << num_fell_back.load() << " of "
                 << num_sentences.load()
                 << " sentences fell back to converter accents";
  }
  return absl::OkStatus();
}

// Keihan-type analysis without stage 2 (--keihan_mode=converter|rules): each
// sentence is analyzed by `stage1` (--model) and its accents are converted.
template <typename Stage1T>
absl::Status ProcessConverted(const Stage1T& stage1,
                              KeihanConversion conversion, const Config& config,
                              bool input_is_plain) {
  ABSL_RETURN_IF_ERROR(ValidateStage1Model(stage1, "Keihan conversion"));
  const TwoStageOptions options{.normalize_input = config.normalize_input};
  const auto analyze = [&](absl::string_view text) {
    return AnalyzeConverted(stage1, text, conversion, options);
  };
  const bool keihan_fields = config.output_keihan_fields.value_or(true);
  if (input_is_plain) {
    return ProcessPlainText(
        config, keihan_fields,
        [&](std::string line, size_t /*index*/) { return analyze(line); });
  }
  return ProcessCorpus(
      config, keihan_fields,
      [&](const AnnotatedSentence& sentence, size_t /*index*/) {
        return analyze(Detokenize(sentence));
      });
}

}  // namespace
}  // namespace mecari

int main(int argc, char* argv[]) {
  InitGoogle(argv[0], &argc, &argv, true);

  std::string input_path = absl::GetFlag(FLAGS_input);
  QCHECK(!input_path.empty()) << "--input is required";
  std::string output_path = absl::GetFlag(FLAGS_output);
  QCHECK(!output_path.empty()) << "--output is required";

  const std::string input_format_flag = absl::GetFlag(FLAGS_input_format);
  bool input_is_plain = false;
  if (input_format_flag == "plain") {
    input_is_plain = true;
  } else if (input_format_flag == "corpus") {
    input_is_plain = false;
  } else if (input_format_flag == "detect") {
    input_is_plain =
        !mecari::CorpusFormatFromFlags("input", input_path, input_format_flag)
             .ok();
  } else {
    LOG(FATAL) << "Invalid --input_format " << input_format_flag;
  }

  std::string output_format_flag = absl::GetFlag(FLAGS_output_format);
  if (output_format_flag.empty()) {
    output_format_flag =
        absl::StartsWith(output_path, "/dev/") ? "mcorpus" : "detect";
  }
  const auto output_format = mecari::GetCorpusFormatFromFlagsOrDie(
      "output", output_path, output_format_flag);

  mecari::Config config = {input_path,
                           output_path,
                           absl::GetFlag(FLAGS_normalize_input),
                           absl::GetFlag(FLAGS_predict_accents),
                           absl::GetFlag(FLAGS_apply_markup_constraints),
                           absl::GetFlag(FLAGS_ignore_markup_pitch_accent),
                           output_format,
                           absl::GetFlag(FLAGS_output_keihan_fields)};

  const std::string keihan_accent_model =
      absl::GetFlag(FLAGS_keihan_accent_model);
  std::string keihan_mode = absl::GetFlag(FLAGS_keihan_mode);
  // --keihan_mode and --keihan_accent_model imply --keihan and take
  // precedence over --keihan=false (absl does not tell an explicit false from
  // the default; see the --keihan help).
  const bool keihan = absl::GetFlag(FLAGS_keihan) || !keihan_mode.empty() ||
                      !keihan_accent_model.empty();
  if (keihan && keihan_mode.empty()) {
    keihan_mode = keihan_accent_model.empty() ? "converter" : "two_stage";
  }
  if (keihan) {
    QCHECK(keihan_mode == "converter" || keihan_mode == "two_stage" ||
           keihan_mode == "rules")
        << "Invalid --keihan_mode " << keihan_mode
        << " (converter, two_stage or rules)";
    QCHECK(!config.apply_markup_constraints)
        << "Keihan-type analysis does not support --apply_markup_constraints";
    QCHECK(config.predict_accents)
        << "Keihan-type analysis needs --predict_accents";
    QCHECK_EQ(keihan_mode == "two_stage", !keihan_accent_model.empty())
        << "--keihan_accent_model is needed for, and only for, "
           "--keihan_mode=two_stage";
  }
  if (keihan && keihan_mode != "two_stage") {
    const mecari::KeihanConversion conversion =
        keihan_mode == "rules" ? mecari::KeihanConversion::kRules
                               : mecari::KeihanConversion::kLearnedConverter;
    CHECK_OK(mecari::LoadJapaneseAnalyzer(
        absl::GetFlag(FLAGS_model), [&](auto stage1) {
          return mecari::ProcessConverted(stage1, conversion, config,
                                          input_is_plain);
        }));
    return 0;
  }
  if (keihan) {
    CHECK_OK(mecari::LoadJapaneseAnalyzer(
        absl::GetFlag(FLAGS_model), [&](auto stage1) {
          return mecari::LoadJapaneseAnalyzer(
              keihan_accent_model, [&](auto stage2) {
                return mecari::ProcessTwoStage(stage1, stage2, config,
                                               input_is_plain);
              });
        }));
    return 0;
  }

  CHECK_OK(mecari::LoadJapaneseAnalyzer(
      absl::GetFlag(FLAGS_model), [&](auto analyzer) {
        if (input_is_plain) {
          return mecari::ProcessPlainText(analyzer, config);
        } else {
          return mecari::ProcessCorpus(analyzer, config);
        }
      }));

  return 0;
}
