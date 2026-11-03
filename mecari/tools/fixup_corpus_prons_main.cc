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

// 1. Fixes elongated prons tokenization in a corpus, e.g.:
//    ちゅ{ちゅ}うに{ーに} -> ちゅうに{ちゅーに}
//
// 2. Replaces visually similar non-Hiragana with Hiragana, e.g.:
//    ベ -> べ   (left is katakana)

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "absl/flags/flag.h"
#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/strings/match.h"
#include "absl/strings/str_replace.h"
#include "absl/strings/string_view.h"
#include "gloop/base/init_google.h"
#include "google/protobuf/message.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "mecari/corpus.pb.h"
#include "mecari/corpus_format_flag.h"
#include "mecari/corpus_to_ltsv.h"
#include "mecari/detokenizer.h"
#include "mecari/io.h"
#include "mecari/japanese_mcorpus_format.h"
#include "mecari/japanese_moras.h"
#include "mecari/proto_util.h"
#include "mecari/special_prons.h"

ABSL_FLAG(std::string, input, "/dev/stdin", "Input path.");
ABSL_FLAG(std::string, input_format, "detect",
          "Input format: ltsv or mcorpus.");
ABSL_FLAG(std::string, output, "/dev/stdout", "Output path.");
ABSL_FLAG(std::string, output_format, "detect",
          "Output format: ltsv or mcorpus.");
ABSL_FLAG(bool, insert_spaces, false,
          "If true, heuristically insert spaces between tokens. Use for "
          "corpora without whitespace information");
ABSL_FLAG(bool, add_line_summary, false,
          "If true, will add annotate each sentence with the "
          "source file and line number.");

namespace {
enum class CorpusFormat { LTSV, MCORPUS };
}

namespace mecari {
namespace {

void FixNonHiraganInProns(Token* token) {
  for (auto& part : *token->mutable_pron_parts())
    absl::StrReplaceAll({{"ベ", "べ"}, {"ペ", "ぺ"}, {"－", "ー"}, {"―", "ー"}},
                        part.mutable_pron());
}

void FixNonHiraganInProns(TrainingCorpus* corpus) {
  for (auto& sentence : *corpus->mutable_sentences())
    for (auto& token : *sentence.mutable_tokens()) FixNonHiraganInProns(&token);
}

absl::Status MergeAppendPronPart(
    const Token::PronPart& pron_part,
    google::protobuf::RepeatedPtrField<Token::PronPart>* new_pron_parts) {
  auto& prev_part = *new_pron_parts->Mutable(new_pron_parts->size() - 1);
  if (pron_part.has_accent()) {
    if (pron_part.accent().begin_group()) {
      return absl::InvalidArgumentError("Invalid annotation ^ー");
    }
    if (pron_part.accent().type() != 0) {
      if (prev_part.accent().type() != 0) {
        return absl::InvalidArgumentError("Multiple !");
      } else if (!prev_part.has_accent()) {
        return absl::InvalidArgumentError(
            "Invalid accent annotation: Down-pitch without "
            "phrase start");
      }
      prev_part.mutable_accent()->set_type(LengthInMora(prev_part.pron()) +
                                           pron_part.accent().type());
    }
  }
  prev_part.mutable_pron()->append(pron_part.pron());
  return absl::OkStatus();
}

absl::Status MergePronsStartingWithElongation(TrainingCorpus* corpus) {
  std::vector<int> to_delete;
  for (auto& sentence : *corpus->mutable_sentences()) {
    bool modified = false;
    const auto original_sentence = sentence;
    Token* prev = nullptr;
    for (std::size_t i = 0; i < sentence.tokens_size(); ++i) {
      auto& token = *sentence.mutable_tokens(i);
      if (token.pron_parts().empty() ||
          !absl::StartsWith(token.pron_parts(0).pron(), "ー")) {
        prev = &token;
        continue;
      }
      if (prev == nullptr) {
        prev = &token;
        LOG(WARNING) << "First sentence token starts with ー:\n"
                     << SerializeMcorpusLine(sentence).value();
        continue;
      }
      modified = true;
      if (token.has_preceding_space()) *prev->mutable_surface() += ' ';
      prev->mutable_surface()->append(token.surface());

      google::protobuf::RepeatedPtrField<Token::PronPart> new_pron_parts;
      const auto add = [&new_pron_parts,
                        &original_sentence](auto& pron_part) -> absl::Status {
        if (new_pron_parts.empty() || IsSpecialPron(pron_part.pron()) ||
            IsSpecialPron(
                new_pron_parts.Get(new_pron_parts.size() - 1).pron())) {
          *new_pron_parts.Add() = std::move(pron_part);
        } else {
          ABSL_RETURN_IF_ERROR(MergeAppendPronPart(pron_part, &new_pron_parts))
              << " after "
              << ToString(new_pron_parts, kMCorpusSentenceFlags)
                     .value_or(google::protobuf::Utf8Format(new_pron_parts[0]))
              << " in:\n"
              << SerializeMcorpusLine(original_sentence).value();
        }
        return absl::OkStatus();
      };
      for (auto& pron_part : *prev->mutable_pron_parts())
        ABSL_RETURN_IF_ERROR(add(pron_part));
      for (auto& pron_part : *token.mutable_pron_parts())
        ABSL_RETURN_IF_ERROR(add(pron_part));
      *prev->mutable_pron_parts() = std::move(new_pron_parts);
      to_delete.push_back(i);
    }
    RemoveAt(sentence.mutable_tokens(), to_delete);
    to_delete.clear();

    if (modified) {
      LOG(INFO) << "Modified sentence:\n"
                << SerializeMcorpusLine(original_sentence).value() << "\n"
                << SerializeMcorpusLine(sentence).value();
    }
  }
  return absl::OkStatus();
}

void InsertSpaces(TrainingCorpus* corpus) {
  for (auto& sentence : *corpus->mutable_sentences()) {
    Token* prev = sentence.mutable_tokens(0);
    for (std::size_t i = 1; i < sentence.tokens_size(); ++i) {
      auto& token = *sentence.mutable_tokens(i);
      if (HasPrecedingSpace(prev->surface(), token.surface()))
        token.set_has_preceding_space(true);
      prev = &token;
    }
  }
}

absl::Status Convert(absl::string_view input_glob, CorpusFormat input_format,
                     absl::string_view output_path,
                     CorpusFormat output_format) {
  TrainingCorpus corpus;
  ABSL_ASSIGN_OR_RETURN(const auto input_paths, io::GetFilenames(input_glob));
  for (const auto& input_path : input_paths) {
    switch (input_format) {
      case CorpusFormat::LTSV:
        ABSL_RETURN_IF_ERROR(
            io::LoadTrainingCorpusFromLTSV(input_path, &corpus));
        break;
      case CorpusFormat::MCORPUS:
        ABSL_RETURN_IF_ERROR(io::LoadMcorpus(
            input_path, &corpus,
            /*add_line_summary=*/absl::GetFlag(FLAGS_add_line_summary)));
        break;
    }
  }

  ABSL_RETURN_IF_ERROR(MergePronsStartingWithElongation(&corpus));
  FixNonHiraganInProns(&corpus);

  if (absl::GetFlag(FLAGS_insert_spaces)) InsertSpaces(&corpus);

  switch (output_format) {
    case CorpusFormat::LTSV:
      return io::SaveTrainingCorpusAsLTSV(output_path, corpus);
    case CorpusFormat::MCORPUS:
      return io::SaveMcorpus(corpus, output_path);
  }
}

}  // namespace
}  // namespace mecari

int main(int argc, char* argv[]) {
  InitGoogle(argv[0], &argc, &argv, true);
  const std::string input_path = absl::GetFlag(FLAGS_input);
  QCHECK(!input_path.empty()) << "--input is required";
  const std::string output_path = absl::GetFlag(FLAGS_output);
  QCHECK(!output_path.empty()) << "--output is required";
  QCHECK_OK(mecari::Convert(
      input_path,
      mecari::GetCorpusFormatFromFlagsOrDie("input", input_path,
                                            absl::GetFlag(FLAGS_input_format)),
      output_path,
      mecari::GetCorpusFormatFromFlagsOrDie(
          "output", output_path, absl::GetFlag(FLAGS_output_format))));
  return 0;
}
