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

#include <cstddef>
#include <string>
#include <utility>

#include "absl/flags/flag.h"
#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/status_macros.h"
#include "absl/types/span.h"
#include "gloop/base/init_google.h"
#include "mecari/corpus.pb.h"
#include "mecari/detokenizer.h"
#include "mecari/io.h"

ABSL_FLAG(std::string, input_a, "", "Path to corpus A");
ABSL_FLAG(std::string, input_b, "", "Path to corpus B");
ABSL_FLAG(std::size_t, max_diffs, 1,
          "Maximum number of non-consecutive diffs allowed per sentence. If "
          "there are more than this many diffs, the sentence is skipped.");
ABSL_FLAG(std::string, output, "/dev/stdout",
          "Produces an mcorpus with only the diffs between A and B, annotated "
          "with pron from B.");

namespace mecari {

struct Spans {
  absl::Span<const Token* const> a_tokens;
  absl::Span<const Token* const> b_tokens;
};

std::string ConcatTokenProns(absl::Span<const Token* const> tokens) {
  std::size_t len = 0;
  for (const auto* const token : tokens)
    for (const auto& part : token->pron_parts()) len += part.pron().size();
  std::string result;
  result.reserve(len);
  for (const auto* const token : tokens)
    for (const auto& part : token->pron_parts()) result.append(part.pron());
  return result;
}

bool SpanPronsEq(const Spans& spans) {
  return ConcatTokenProns(spans.a_tokens) == ConcatTokenProns(spans.b_tokens);
}

// Find the next token spans that cover the same surface span and align on token
// boundaries in a and b.
Spans FindNextSpans(const AnnotatedSentence& sentence_a,
                    std::size_t from_a_token_index,
                    const AnnotatedSentence& sentence_b,
                    std::size_t from_b_token_index) {
  const auto surface_len = [](const Token& token) {
    return token.surface().size() +
           static_cast<std::size_t>(token.has_preceding_space());
  };
  std::size_t num_a_tokens = 1, num_b_tokens = 1;
  std::size_t a_len = surface_len(sentence_a.tokens(from_a_token_index)),
              b_len = surface_len(sentence_b.tokens(from_b_token_index));
  while (a_len != b_len) {
    while (a_len < b_len) {
      a_len +=
          surface_len(sentence_a.tokens(from_a_token_index + num_a_tokens));
      ++num_a_tokens;
    }
    while (b_len < a_len) {
      b_len +=
          surface_len(sentence_b.tokens(from_b_token_index + num_b_tokens));
      ++num_b_tokens;
    }
  }
  return Spans{absl::MakeConstSpan(sentence_a.tokens())
                   .subspan(from_a_token_index, num_a_tokens),
               absl::MakeConstSpan(sentence_b.tokens())
                   .subspan(from_b_token_index, num_b_tokens)};
}

absl::Status CheckSurfacesEq(const AnnotatedSentence& sentence_a,
                             const AnnotatedSentence& sentence_b) {
  const std::string surface_a = Detokenize(sentence_a);
  const std::string surface_b = Detokenize(sentence_b);
  if (surface_a != surface_b) {
    return absl::StatusBuilder(absl::StatusCode::kInvalidArgument)
           << "Surfaces do not match.\nSurface A: [" << surface_a
           << "]\nSurface B: [" << surface_b << "]";
  }
  return absl::OkStatus();
}

absl::Status GetDiff(const AnnotatedSentence& sentence_a,
                     const AnnotatedSentence& sentence_b,
                     AnnotatedSentence* out, std::size_t* num_diffs_out) {
  ABSL_RETURN_IF_ERROR(CheckSurfacesEq(sentence_a, sentence_b));
  *num_diffs_out = 0;
  std::size_t a_i = 0, b_i = 0;
  while (a_i < sentence_a.tokens_size()) {
    const auto spans = FindNextSpans(sentence_a, a_i, sentence_b, b_i);
    a_i += spans.a_tokens.size();
    b_i += spans.b_tokens.size();
    if (SpanPronsEq(spans)) {
      for (const auto* const token : spans.b_tokens) {
        auto* out_token = out->add_tokens();
        out_token->set_surface(token->surface());
        out_token->set_has_preceding_space(token->has_preceding_space());
      }
    } else {
      for (const auto* const token : spans.b_tokens) {
        auto* out_token = out->add_tokens();
        out_token->set_surface(token->surface());
        out_token->set_has_preceding_space(token->has_preceding_space());
        out_token->mutable_pron_parts()->Reserve(token->pron_parts_size());
        for (auto& pron_part : token->pron_parts())
          out_token->add_pron_parts()->set_pron(pron_part.pron());
      }
      ++(*num_diffs_out);
    }
  }
  return absl::OkStatus();
}

absl::Status Run() {
  const std::string input_path_a = absl::GetFlag(FLAGS_input_a);
  QCHECK(!input_path_a.empty()) << "--input_a is required";
  const std::string input_path_b = absl::GetFlag(FLAGS_input_b);
  QCHECK(!input_path_b.empty()) << "--input_b is required";
  const std::string output_path = absl::GetFlag(FLAGS_output);
  QCHECK(!output_path.empty()) << "--output is required";

  const std::size_t max_diffs = absl::GetFlag(FLAGS_max_diffs);
  QCHECK_GT(max_diffs, 0) << "--max_diffs must be positive";

  TrainingCorpus corpus_a, corpus_b;
  ABSL_RETURN_IF_ERROR(io::LoadTrainingCorpusFromFile(input_path_a, &corpus_a));
  ABSL_RETURN_IF_ERROR(io::LoadTrainingCorpusFromFile(input_path_b, &corpus_b));

  TrainingCorpus output_corpus;
  std::size_t no_diff_count = 0, too_many_diffs_count = 0;
  QCHECK_EQ(corpus_a.sentences_size(), corpus_b.sentences_size());
  const std::size_t num_sentences = corpus_a.sentences_size();
  for (std::size_t i = 0; i < num_sentences; ++i) {
    AnnotatedSentence out_sentence;
    std::size_t num_diffs;
    ABSL_RETURN_IF_ERROR(GetDiff(corpus_a.sentences(i), corpus_b.sentences(i),
                                 &out_sentence, &num_diffs))
        << "\nwhere i=" << i;
    if (num_diffs == 0) {
      ++no_diff_count;
      continue;
    } else if (num_diffs > max_diffs) {
      ++too_many_diffs_count;
      continue;
    }
    *output_corpus.add_sentences() = std::move(out_sentence);
  }

  if (no_diff_count > 0) {
    LOG(INFO) << "Sentences without diffs: " << no_diff_count;
  }
  if (too_many_diffs_count > 0) {
    LOG(INFO) << "Sentences with more than " << max_diffs
              << " diffs: " << too_many_diffs_count;
  }
  LOG(INFO) << "Saving " << output_corpus.sentences_size() << " sentences";

  return io::SaveMcorpus(output_corpus, output_path);
}

}  // namespace mecari

int main(int argc, char* argv[]) {
  InitGoogle(argv[0], &argc, &argv, /*remove_flags=*/true);
  QCHECK_OK(mecari::Run());
  return 0;
}
