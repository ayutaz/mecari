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

#include "mecari/pron_converter/pron_aligner.h"

#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "absl/strings/string_view.h"
#include "mecari/japanese_moras.h"
#include "mecari/pron_converter/pron_aligner_data.h"
#include "subako_nlp/mallocator/freelist.h"
#include "subako_nlp/unicode/utf8_decode.h"

namespace mecari::japanese_pron_aligner {
namespace {
using ::subako_nlp::Utf8StrLen;
}

PronAligner::PronAligner(const PronAlignerData& pron_aligner_data,
                         absl::string_view surface, absl::string_view pron,
                         bool allow_robust_alignment)
    : pron_aligner_data_(pron_aligner_data) {
  const std::vector<absl::string_view> surfaces = SplitIntoMoras(
      surface, MoraIterator::kYieldNonMoraAsIndividualCodePoints);
  const std::vector<absl::string_view> prons =
      SplitIntoMoras(pron, MoraIterator::kYieldNonMoraAsIndividualCodePoints);

  struct Token {
    absl::string_view pron;
    uint32_t cost = 0;
    uint32_t backtrace_cost = 0;
    Token* prev = nullptr;
  };

  constexpr int kTokenSize = 128;
  ::subako_nlp::mallocator::FreeList<Token> allocator(kTokenSize);
  std::vector<std::vector<Token*>> tokens(surfaces.size() + 2);
  for (auto& token : tokens) token.reserve(8);

  auto NewToken = [&allocator]() {
    Token* token = allocator.Allocate();
    token->backtrace_cost = 0;
    token->cost = 0;
    token->prev = nullptr;
    return token;
  };

  Token* bos = NewToken();
  bos->pron = absl::string_view(pron.data(), 0);
  tokens[0].push_back(bos);

  Token* eos = NewToken();
  eos->pron = absl::string_view(pron.data() + pron.size(), 0);
  tokens[surfaces.size() + 1].push_back(eos);

  constexpr int kMaxLength = 8;

  // The costs of Robust alignment.
  // kRobustAlignmentCost[k - 1] stores the cost of the pron of length `k`.
  // The cost of length 2 is the smallest, reflecting the average length of
  // pron for single Kanji. Multiply kRobustAlignmentCostBase to get the actual
  // cost. The cost increases non-linearly to prefer shorter pron.
  static constexpr uint32_t kRobustAlignmentCostWeight[kMaxLength] = {
      10, 5, 20, 30, 50, 80, 120, 170,
  };

  for (int i = 0; i < surfaces.size(); ++i) {
    const int range_begin = i;
    const int range_end = prons.size() - surfaces.size() + i;
    if (range_end < range_begin) {
      MakeUnaligned(surface, pron);
      return;
    }
    for (int j = range_begin; j <= range_end; ++j) {
      const int length = std::min<int>(kMaxLength, range_end - range_begin + 1);
      for (int k = 0; k < length; ++k) {
        if (j + k > range_end || (i == 0 && j >= 1) ||
            (i == surfaces.size() - 1 && j + k < range_end)) {
          continue;
        }
        auto sub_pron = absl::string_view(
            prons[j].data(), j + k + 1 == prons.size()
                                 ? pron.data() + pron.size() - prons[j].data()
                                 : prons[j + k + 1].data() - prons[j].data());
        uint32_t cost = 0;
        if (!GetAlignmentCost(pron_aligner_data_, surfaces[i], sub_pron,
                              &cost)) {
          if (allow_robust_alignment) {
            cost = kRobustAlignmentCostWeight[k] * kRobustAlignmentCostBase;
          } else {
            continue;
          }
        }
        Token* token = NewToken();
        token->pron = sub_pron;
        token->cost = cost;
        tokens[i + 1].push_back(token);
      }
    }
  }

  for (int i = 1; i < tokens.size(); ++i) {
    for (Token* rtoken : tokens[i]) {
      const std::size_t rpos =
          static_cast<std::size_t>(rtoken->pron.data() - pron.data());
      uint32_t best_cost = INT_MAX;
      Token* best_token = nullptr;
      for (Token* ltoken : tokens[i - 1]) {
        const std::size_t lpos = static_cast<std::size_t>(
            ltoken->pron.data() - pron.data() + ltoken->pron.size());
        if (rpos != lpos || (i > 1 && ltoken->prev == nullptr)) continue;
        const uint32_t cost = ltoken->backtrace_cost + rtoken->cost;
        if (best_cost > cost) {
          best_token = ltoken;
          best_cost = cost;
        }
      }
      // TODO: Implements workaround for best_token == nullptr.
      rtoken->prev = best_token;
      rtoken->backtrace_cost = best_cost;
    }
  }

  if (eos->prev == nullptr) {
    MakeUnaligned(surface, pron);
    return;
  }

  // Backtrace.
  alignment_.resize(surfaces.size());
  int index = surfaces.size() - 1;

  // Not allow to have contiguous robust alignments.
  auto is_invalid_alignment = [](uint32_t prev_cost, uint32_t cur_cost) {
    return (prev_cost > kRobustAlignmentCostBase &&
            cur_cost > kRobustAlignmentCostBase);
  };

  cost_ = 0;
  std::uint32_t prev_cost = 0;
  for (Token* token = eos->prev; index >= 0 && token->prev != nullptr;
       token = token->prev) {
    if (is_invalid_alignment(prev_cost, token->cost)) break;
    alignment_[index] = std::make_pair(surfaces[index], token->pron);
    prev_cost = token->cost;
    cost_ += token->cost;
    --index;
  }

  if (index != -1) {
    MakeUnaligned(surface, pron);
    return;
  }

  MakeSurface2Alignment();
}

PronAligner::~PronAligner() = default;

absl::string_view PronAligner::slice_pron(int begin, int end) const {
  if (end == 0) return "";
  const int b = surface2aligment_[begin];
  const int e = surface2aligment_[end - 1];
  if (b <= e && (begin == 0 || surface2aligment_[begin - 1] != b) &&
      (end == surface2aligment_.size() || surface2aligment_[end] != e)) {
    const std::size_t len = static_cast<std::size_t>(
        alignment_[e].second.data() - alignment_[b].second.data() +
        alignment_[e].second.size());
    return absl::string_view(alignment_[b].second.data(), len);
  }
  return "";
}

void PronAligner::MakeUnaligned(absl::string_view surface,
                                absl::string_view pron) {
  alignment_ = {{surface, pron}};
  cost_ = kUnalignedCost;
  MakeSurface2Alignment();
}

void PronAligner::MakeSurface2Alignment() {
  surface2aligment_.clear();
  for (int i = 0; i < alignment_.size(); ++i) {
    const int size = Utf8StrLen(alignment_[i].first).value();
    for (int n = 0; n < size; ++n) surface2aligment_.emplace_back(i);
  }
  surface2aligment_.emplace_back(alignment_.size());
}

bool GetAlignmentCost(const PronAlignerData& pron_aligner_data,
                      absl::string_view surface, absl::string_view pron,
                      std::uint32_t* cost) {
  const std::optional<uint16_t> result =
      pron_aligner_data.GetCost(surface, pron);
  if (!result.has_value()) return false;
  *cost = static_cast<std::uint32_t>(result.value());
  return true;
}

namespace {
PronAlignment GetPronAlignmentInternal(absl::string_view surface,
                                       absl::string_view pron,
                                       const PronAlignerData& pron_aligner_data,
                                       bool allow_robust_alignment,
                                       std::uint32_t* cost) {
  const PronAligner aligner(pron_aligner_data, surface, pron,
                            allow_robust_alignment);
  if (cost) *cost = aligner.cost();
  return aligner.alignment();
}
}  // namespace

PronAlignment GetPronAlignment(absl::string_view surface,
                               absl::string_view pron,
                               const PronAlignerData& pron_aligner_data,
                               std::uint32_t* cost) {
  return GetPronAlignmentInternal(surface, pron, pron_aligner_data,
                                  false /* =allow_robust_alignment */, cost);
}

PronAlignment GetRobustPronAlignment(absl::string_view surface,
                                     absl::string_view pron,
                                     const PronAlignerData& pron_aligner_data,
                                     std::uint32_t* cost) {
  return GetPronAlignmentInternal(surface, pron, pron_aligner_data,
                                  true /* =allow_robust_alignment */, cost);
}

}  // namespace mecari::japanese_pron_aligner
