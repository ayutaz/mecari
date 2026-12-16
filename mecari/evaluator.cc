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

#include "mecari/evaluator.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/inlined_vector.h"
#include "absl/log/log.h"
#include "absl/random/uniform_int_distribution.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "gloop/util/hash/farmhash.h"
#include "gloop/util/status/ret_check.h"
#include "google/protobuf/message.h"
#include "mecari/corpus.pb.h"
#include "mecari/corpus/sentence_has_accents.h"
#include "mecari/corpus_to_ltsv.h"
#include "mecari/detokenizer.h"
#include "mecari/pitch_accent/japanese_corpus_pitch_accent.h"
#include "mecari/special_prons.h"
#include "subako_nlp/structured_perceptron/evaluation.pb.h"
#include "subako_nlp/unicode/utf8_decode.h"

namespace mecari::evaluation {

using ::subako_nlp::evaluation::ConfusionMatrix;
using ::subako_nlp::evaluation::Metrics;

namespace {

using ::subako_nlp::UnsafeConsumeFirstUtf8CodePoint;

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

std::string GetPron(const AnnotatedSentence& sentence) {
  if (sentence.tokens_size() == 0) return "";

  const auto join_prons = [](const Token& token) {
    return absl::StrJoin(token.pron_parts(), "",
                         [](std::string* out, const Token::PronPart& part) {
                           if (part.pron() != kEmptyPron)
                             out->append(part.pron());
                         });
  };

  std::string prev;
  std::string result;
  for (const auto& token : sentence.tokens()) {
    std::string pron = join_prons(token);
    if (HasPrecedingSpace(prev, pron)) result += ' ';
    absl::StrAppend(&result, pron);
    prev = std::move(pron);
  }

  absl::RemoveExtraAsciiWhitespace(&result);

  return result;
}

std::vector<std::uint64_t> GetNGramSequence(absl::string_view text, int ngram) {
  std::vector<char32_t> uc;
  while (!text.empty()) uc.push_back(UnsafeConsumeFirstUtf8CodePoint(&text));
  std::vector<std::uint64_t> result;
  const int size = static_cast<int>(uc.size()) - ngram + 1;
  for (int i = 0; i < size; ++i) {
    std::vector<char32_t> chunk(ngram, 0);
    for (int n = 0; n < ngram; ++n) {
      if (i + n < uc.size()) chunk[n] = uc[i + n];
    }
    result.push_back(farmhash::farmhashna::Hash64(
        reinterpret_cast<const char*>(chunk.data()), sizeof(chunk[0]) * ngram));
  }
  return result;
}

namespace {

std::size_t SurfaceLen(const Token& token) {
  return token.surface().size() + (token.has_preceding_space() ? 1 : 0);
}

std::size_t TotalSurfaceLen(absl::Span<const Token* const> tokens) {
  std::size_t result = 0;
  for (const auto* const token : tokens) result += SurfaceLen(*token);
  return result;
}

// Returns all tokens from `from_index` with `pos <= max_pos`.
absl::Span<const Token* const> TokensFromIndexUntilPos(
    const AnnotatedSentence& sentence, std::size_t from_index,
    std::size_t cur_pos, std::size_t max_pos) {
  std::size_t end_index = from_index;
  while (end_index < sentence.tokens_size() &&
         cur_pos + SurfaceLen(sentence.tokens(end_index)) <= max_pos) {
    cur_pos += SurfaceLen(sentence.tokens(end_index));
    ++end_index;
  }
  return absl::MakeSpan(sentence.tokens())
      .subspan(from_index, end_index - from_index);
}

// Returns true if the given oracle token is a COMPOUND sil token,
// and the given predicted tokens are a sequence of sil or empty pron tokens
// with at least one sil.
bool IsSilMatch(const Token& oracle_token,
                absl::Span<const Token* const> predicted_span) {
  if (!(oracle_token.token_type() == Token::COMPOUND &&
        oracle_token.pron_parts_size() == 1 &&
        oracle_token.pron_parts(0).pron() == kAnySil))
    return false;

  // Oracle COMPOUND sil token can span several sil or empty pron tokens,
  // as long as at least one of them is a sil token.
  return absl::c_any_of(
             predicted_span,
             [](const Token* const token) { return IsSilToken(*token); }) &&
         absl::c_all_of(predicted_span, [](const Token* const token) {
           return IsSilToken(*token) || IsEmptyPronToken(*token);
         });
}

}  // namespace

absl::StatusOr<ConfusionMatrix> EvaluateTokensInternal(
    const AnnotatedSentence& oracle, const AnnotatedSentence& predicted,
    std::function<bool(const Token&, const Token&)> comp) {
  ConfusionMatrix cmatrix;

  int oracle_index = 0;
  int oracle_pos = 0;
  int predicted_index = 0;
  int predicted_pos = 0;

  std::size_t num_skipped_oracle = 0;
  std::size_t num_skipped_predicted = 0;

  while (oracle_index < oracle.tokens_size() &&
         predicted_index < predicted.tokens_size()) {
    if (oracle_pos == predicted_pos) {
      const auto& oracle_token = oracle.tokens(oracle_index);
      const std::size_t next_oracle_pos = oracle_pos + SurfaceLen(oracle_token);
      const auto predicted_span = TokensFromIndexUntilPos(
          predicted, predicted_index, predicted_pos, next_oracle_pos);

      if (oracle_token.token_type() == Token::LITERAL &&
          !predicted_span.empty()) {
        // Oracle LITERAL token can span several predicted tokens:
        predicted_pos += TotalSurfaceLen(predicted_span);
        predicted_index += predicted_span.size();
        num_skipped_predicted += predicted_span.size();
        ++num_skipped_oracle;
      } else if (IsSilMatch(oracle_token, predicted_span)) {
        predicted_pos += TotalSurfaceLen(predicted_span);
        predicted_index += predicted_span.size();
        cmatrix.set_true_positive(cmatrix.true_positive() + 1);
        num_skipped_predicted += predicted_span.size() - 1;
      } else {
        if (comp(oracle_token, predicted.tokens(predicted_index))) {
          cmatrix.set_true_positive(cmatrix.true_positive() + 1);
        }
        predicted_pos += SurfaceLen(predicted.tokens(predicted_index));
        ++predicted_index;
      }
      oracle_pos = next_oracle_pos;
      ++oracle_index;
    } else if (predicted_pos < oracle_pos) {
      predicted_pos += SurfaceLen(predicted.tokens(predicted_index));
      ++predicted_index;
    } else {
      oracle_pos += SurfaceLen(oracle.tokens(oracle_index));
      ++oracle_index;
    }
  }

  cmatrix.set_false_positive(predicted.tokens_size() - cmatrix.true_positive() -
                             num_skipped_predicted);
  cmatrix.set_false_negative(oracle.tokens_size() - cmatrix.true_positive() -
                             num_skipped_oracle);

  if (cmatrix.false_positive() == 0 && cmatrix.false_negative() == 0)
    cmatrix.set_exact(1);

  return cmatrix;
}

std::size_t LcsLength(absl::Span<const std::uint64_t> a,
                      absl::Span<const std::uint64_t> b) {
  if (a.size() < b.size()) std::swap(a, b);
  if (b.empty()) return 0;
  absl::InlinedVector<std::size_t, 64> dp(b.size(), 0);
  for (const std::uint64_t x : a) {
    std::size_t prev = 0;
    for (std::size_t j = 0; j < b.size(); ++j) {
      const std::size_t temp = dp[j];
      if (x == b[j]) {
        dp[j] = prev + 1;
      } else if (j > 0 && dp[j - 1] > dp[j]) {
        dp[j] = dp[j - 1];
      }
      prev = temp;
    }
  }
  return dp.back();
}

absl::StatusOr<ConfusionMatrix> EvaluatePronInternal(
    absl::string_view oracle_pron, absl::string_view predicted_pron,
    int ngram) {
  // TODO: Add support for LITERAL and COMPOUND sil tokens.
  RET_CHECK_GE(ngram, 1);
  const auto oracle_chars = GetNGramSequence(oracle_pron, ngram);
  const auto predicted_chars = GetNGramSequence(predicted_pron, ngram);

  const std::size_t tp = LcsLength(oracle_chars, predicted_chars);

  ConfusionMatrix cmatrix;
  cmatrix.set_true_negative(0);
  cmatrix.set_true_positive(tp);
  cmatrix.set_false_positive(predicted_chars.size() - tp);
  cmatrix.set_false_negative(oracle_chars.size() - tp);

  if (oracle_chars == predicted_chars) cmatrix.set_exact(1);

  return cmatrix;
}

bool CompareSurface(const Token& oracle, const Token& predicted) {
  return oracle.surface() == predicted.surface();
}

bool ComparePron(const Token& oracle, const Token& predicted) {
  // If the oracle has no known pron, any predicted token matches it.
  if (oracle.pron_parts().empty() || IsUnkToken(oracle)) return true;

  // If the oracle is "sil", any specific predicted sil mathes it.
  if (oracle.token_type() == Token::COMPOUND && oracle.pron_parts_size() == 1 &&
      oracle.pron_parts(0).pron() == kAnySil && IsSilToken(predicted))
    return true;

  if (oracle.pron_parts_size() != predicted.pron_parts_size()) return false;
  for (int i = 0; i < oracle.pron_parts_size(); ++i) {
    if (oracle.pron_parts(i).pron() != predicted.pron_parts(i).pron())
      return false;
  }
  return true;
}

bool CompareAccent(const Token& oracle, const Token& predicted) {
  const auto has_accent = [](const Token::PronPart& pron_part) {
    return pron_part.has_accent();
  };
  if (!absl::c_all_of(oracle.pron_parts(), has_accent) ||
      !absl::c_all_of(predicted.pron_parts(), has_accent))
    return true;
  if (oracle.pron_parts_size() != predicted.pron_parts_size()) return false;
  for (int i = 0; i < oracle.pron_parts_size(); ++i) {
    const auto& oracle_accent = oracle.pron_parts(i).accent();
    const auto& predicted_accent = predicted.pron_parts(i).accent();
    if (oracle_accent.begin_group() != predicted_accent.begin_group() ||
        oracle_accent.type() != predicted_accent.type())
      return false;
    // The Keihan-type register is a phrase property: compare it on phrase
    // starts only.
    if (oracle_accent.begin_group() &&
        oracle_accent.low_onset() != predicted_accent.low_onset())
      return false;
  }
  return true;
}

bool IsSameSegmentationPron(const AnnotatedSentence& oracle,
                            const AnnotatedSentence& predicted) {
  if (oracle.tokens_size() != predicted.tokens_size()) return false;
  for (int i = 0; i < oracle.tokens_size(); ++i) {
    const auto& oracle_token = oracle.tokens(i);
    const auto& predicted_token = predicted.tokens(i);
    if (!CompareSurface(oracle_token, predicted_token) ||
        !ComparePron(oracle_token, predicted_token))
      return false;
  }
  return true;
}

bool IsSameAccent(const AnnotatedSentence& oracle,
                  const AnnotatedSentence& predicted) {
  if (oracle.tokens_size() != predicted.tokens_size()) return false;
  for (int i = 0; i < oracle.tokens_size(); ++i) {
    const auto& oracle_token = oracle.tokens(i);
    const auto& predicted_token = predicted.tokens(i);
    if (!CompareAccent(oracle_token, predicted_token)) return false;
  }
  return true;
}

}  // namespace

absl::StatusOr<ConfusionMatrix> Evaluate(const AnnotatedSentence& oracle,
                                         const AnnotatedSentence& predicted,
                                         EvaluationType type) {
  // Assumes that accent-labels are fully annotated. Makes evaluation
  // there is at least one token with accent,.
  // TODO: Support partial annotation.
  if (type == SEGMENTATION_PRON_ACCENT &&
      !IsPronAccentAnnotationAllowed(oracle)) {
    return ConfusionMatrix();
  }

  switch (type) {
    case SEGMENTATION:
      return EvaluateTokensInternal(oracle, predicted, CompareSurface);
    case SEGMENTATION_PRON:
      return EvaluateTokensInternal(
          oracle, predicted, [](const Token& n1, const Token& n2) {
            return (CompareSurface(n1, n2) && ComparePron(n1, n2));
          });
    case SEGMENTATION_PRON_ACCENT:
      return EvaluateTokensInternal(
          oracle, predicted, [](const Token& n1, const Token& n2) {
            return (CompareSurface(n1, n2) && ComparePron(n1, n2) &&
                    CompareAccent(n1, n2));
          });
    case PRON_1GRAM:
      return EvaluatePronInternal(GetPron(oracle), GetPron(predicted), 1);
    case PRON_2GRAM:
      return EvaluatePronInternal(GetPron(oracle), GetPron(predicted), 2);
    case PRON_3GRAM:
      return EvaluatePronInternal(GetPron(oracle), GetPron(predicted), 3);
    case PRON_4GRAM:
      return EvaluatePronInternal(GetPron(oracle), GetPron(predicted), 4);
    default:
      LOG(ERROR) << "Unknown type: " << static_cast<int>(type);
  }

  return ConfusionMatrix();
}

namespace {

absl::Status ToEvalLine(const Token& token, std::string* out,
                        bool ignore_accents) {
  int flags = LTSV_OUTPUT_SKIP_EOS | LTSV_OUTPUT_SKIP_LEXICAL_ACCENTS |
              LTSV_OUTPUT_SKIP_SUMMARY | LTSV_OUTPUT_SKIP_MECAB_ATTRIBUTES;
  if (ignore_accents) flags |= LTSV_OUTPUT_SKIP_ACCENTS;
  return ToLTSV(token, out, flags);
}

absl::Status SerializeEvalLines(const AnnotatedSentence& sentence,
                                bool ignore_accents,
                                absl::InlinedVector<std::string, 50>& out) {
  const std::size_t size = sentence.tokens_size();
  out.resize(size);
  for (std::size_t i = 0; i < size; ++i) {
    out[i].clear();
    ABSL_RETURN_IF_ERROR(
        ToEvalLine(sentence.tokens(i), &out[i], ignore_accents))
        << google::protobuf::Utf8Format(sentence);
  }
  return absl::OkStatus();
}

struct AlignedTokenRange {
  std::size_t o_begin;
  std::size_t o_end;
  std::size_t p_begin;
  std::size_t p_end;
  bool is_same;
};

}  // namespace

AllMetricAggregator::AllMetricAggregator(bool ignore_accents)
    : ignore_accents_(ignore_accents) {
  aggregators_.resize(EVALUATION_TYPE_SIZE);
}
AllMetricAggregator::~AllMetricAggregator() = default;

absl::Status AllMetricAggregator::Add(const AnnotatedSentence& oracle,
                                      const AnnotatedSentence& predicted) {
  for (int type = 0; type < EVALUATION_TYPE_SIZE; ++type) {
    ABSL_ASSIGN_OR_RETURN(
        const auto cmatrix,
        Evaluate(oracle, predicted, static_cast<EvaluationType>(type)));
    aggregators_[type].Add(cmatrix);
  }
  return absl::OkStatus();
}

void AllMetricAggregator::Merge(const AllMetricAggregator& other) {
  for (std::size_t i = 0; i < aggregators_.size(); ++i) {
    aggregators_[i].Merge(other.aggregators_[i]);
  }
}

absl::StatusOr<subako_nlp::evaluation::Metrics> AllMetricAggregator::Save(
    absl::string_view prefix) const {
  static const auto* kNames = new std::vector<absl::string_view>({
      "segmentation",
      "segmentation_pron",
      "segmentation_pron_accent",
      "pron_1gram",
      "pron_2gram",
      "pron_3gram",
      "pron_4gram",
  });

  subako_nlp::evaluation::Metrics metrics;
  for (int type = 0; type < EVALUATION_TYPE_SIZE; ++type) {
    if (ignore_accents_ && type == SEGMENTATION_PRON_ACCENT) continue;
    ABSL_RETURN_IF_ERROR(aggregators_[type].Save(
        absl::StrCat(prefix, "/", (*kNames)[type]), &metrics));
  }

  return metrics;
}

absl::StatusOr<Metrics> Evaluate(const TrainingCorpus& oracle,
                                 const TrainingCorpus& predicted,
                                 bool ignore_accents,
                                 absl::string_view prefix) {
  RET_CHECK_EQ(oracle.sentences_size(), predicted.sentences_size());
  AllMetricAggregator all(ignore_accents);

  for (int i = 0; i < oracle.sentences_size(); ++i)
    ABSL_RETURN_IF_ERROR(all.Add(oracle.sentences(i), predicted.sentences(i)));

  return all.Save(prefix);
}

absl::StatusOr<std::string> Diff(const AnnotatedSentence& oracle,
                                 const AnnotatedSentence& predicted,
                                 bool ignore_accents) {
  absl::InlinedVector<std::string, 50> oracle_lines;
  absl::InlinedVector<std::string, 50> predicted_lines;
  ABSL_RETURN_IF_ERROR(SerializeEvalLines(oracle, ignore_accents, oracle_lines))
      << "(oracle)";
  ABSL_RETURN_IF_ERROR(
      SerializeEvalLines(predicted, ignore_accents, predicted_lines))
      << "(predicted)";

  if (oracle_lines == predicted_lines) return "";

  const std::size_t o_size = oracle.tokens_size();
  const std::size_t p_size = predicted.tokens_size();
  absl::InlinedVector<AlignedTokenRange, 50> spans;
  std::size_t o_i = 0;
  std::size_t p_i = 0;
  while (o_i < o_size || p_i < p_size) {
    const std::size_t o_start = o_i;
    const std::size_t p_start = p_i;
    if (o_i < o_size && p_i < p_size) {
      std::size_t o_len = SurfaceLen(oracle.tokens(o_i++));
      std::size_t p_len = SurfaceLen(predicted.tokens(p_i++));
      while (o_len != p_len && (o_i < o_size || p_i < p_size)) {
        if (o_len < p_len && o_i < o_size) {
          o_len += SurfaceLen(oracle.tokens(o_i++));
        } else if (p_len < o_len && p_i < p_size) {
          p_len += SurfaceLen(predicted.tokens(p_i++));
        } else {
          o_i = o_size;
          p_i = p_size;
          break;
        }
      }
      if (o_len != p_len) {
        o_i = o_size;
        p_i = p_size;
      }
    } else {
      o_i = o_size;
      p_i = p_size;
    }

    const bool is_same =
        (o_i - o_start == p_i - p_start) &&
        std::equal(oracle_lines.begin() + o_start, oracle_lines.begin() + o_i,
                   predicted_lines.begin() + p_start);
    spans.push_back({o_start, o_i, p_start, p_i, is_same});
  }

  constexpr std::size_t kContextTokens = 4;
  std::string out;
  std::size_t i = 0;
  while (i < spans.size()) {
    if (spans[i].is_same) {
      ++i;
      continue;
    }
    const std::size_t first_diff = i;
    std::size_t last_diff = i;
    while (true) {
      std::size_t next_diff = last_diff + 1;
      while (next_diff < spans.size() && spans[next_diff].is_same) {
        ++next_diff;
      }
      if (next_diff < spans.size() &&
          next_diff - last_diff - 1 <= kContextTokens * 2) {
        last_diff = next_diff;
      } else {
        break;
      }
    }

    const std::size_t ctx_start =
        first_diff > kContextTokens ? first_diff - kContextTokens : 0;
    const std::size_t ctx_end =
        std::min(spans.size(), last_diff + 1 + kContextTokens);

    if (!out.empty()) {
      absl::StrAppend(&out, "...\n");
    }
    for (std::size_t k = ctx_start; k < ctx_end; ++k) {
      const auto& span = spans[k];
      if (span.is_same) {
        for (std::size_t j = span.o_begin; j < span.o_end; ++j) {
          absl::StrAppend(&out, " ", oracle_lines[j], "\n");
        }
      } else {
        for (std::size_t j = span.o_begin; j < span.o_end; ++j) {
          absl::StrAppend(&out, "-", oracle_lines[j], "\n");
        }
        for (std::size_t j = span.p_begin; j < span.p_end; ++j) {
          absl::StrAppend(&out, "+", predicted_lines[j], "\n");
        }
      }
    }
    i = last_diff + 1;
  }
  return out;
}

absl::StatusOr<std::string> Diff(const TrainingCorpus& oracle,
                                 const TrainingCorpus& predicted,
                                 bool ignore_accents, bool shuffle_diffs) {
  RET_CHECK_EQ(oracle.sentences_size(), predicted.sentences_size());
  std::string result;
  const std::size_t num_sentences = oracle.sentences_size();
  const auto process_sentence = [&](int i) -> absl::Status {
    const bool ignore_sentence_accents =
        ignore_accents || !SentenceHasAccents(oracle.sentences(i));
    ABSL_ASSIGN_OR_RETURN(const std::string diff,
                          Diff(oracle.sentences(i), predicted.sentences(i),
                               ignore_sentence_accents));
    if (!diff.empty()) {
      absl::StrAppend(&result, "@ Sentence ", (i + 1), ":");
      absl::string_view summary = oracle.sentences(i).tokens(0).summary();
      if (!summary.empty()) absl::StrAppend(&result, " ", summary);
      absl::StrAppend(&result, "\n", diff, "\n");
    }
    return absl::OkStatus();
  };
  if (shuffle_diffs) {
    std::vector<std::size_t> order;
    order.reserve(num_sentences);
    for (std::size_t i = 0; i < num_sentences; ++i) order.push_back(i);
    std::mt19937_64 rand_gen(std::mt19937_64::default_seed);
    Shuffle(order.begin(), order.end(), &rand_gen);
    for (std::size_t i = 0; i < num_sentences; ++i)
      ABSL_RETURN_IF_ERROR(process_sentence(order[i]));
  } else {
    for (std::size_t i = 0; i < num_sentences; ++i)
      ABSL_RETURN_IF_ERROR(process_sentence(i));
  }
  if (!result.empty()) result.pop_back();  // Remove last newline.
  return result;
}

absl::StatusOr<TrainingCorpus> MispredictedOracleSentences(
    const TrainingCorpus& oracle, const TrainingCorpus& predicted,
    bool ignore_accents) {
  RET_CHECK_EQ(oracle.sentences_size(), predicted.sentences_size());
  TrainingCorpus result;
  for (std::size_t i = 0; i < oracle.sentences_size(); ++i) {
    const auto& oracle_sentence = oracle.sentences(i);
    const auto& predicted_sentence = predicted.sentences(i);
    if (!IsSameSegmentationPron(oracle_sentence, predicted_sentence) ||
        (!ignore_accents && !IsSameAccent(oracle_sentence, predicted_sentence)))
      *result.add_sentences() = oracle_sentence;
  }
  return result;
}

}  // namespace mecari::evaluation
