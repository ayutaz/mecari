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

#ifndef MECARI_PITCH_ACCENT_JAPANESE_ACCENT_FEATURE_EXTRACTOR_H_
#define MECARI_PITCH_ACCENT_JAPANESE_ACCENT_FEATURE_EXTRACTOR_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "absl/container/inlined_vector.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/strings/match.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/base_japanese_node.h"
#include "mecari/counter_suffix/suffix_word_verbalizer.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor_config.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "mecari/pitch_accent/japanese_accent_state.h"
#include "mecari/pitch_accent/japanese_allowed_accent_labels.h"
#include "mecari/special_prons.h"
#include "mecari/subnodes_iterator.h"
#include "subako_nlp/structured_perceptron/feature_indexer.h"

namespace mecari {

class JapaneseAccentFeatureExtractor {
 public:
  static constexpr uint32_t kLatestVersion = 2;

  JapaneseAccentFeatureExtractor();

  JapaneseAccentFeatureExtractor(
      JapaneseAccentFeatureExtractor&& other) noexcept;

  explicit JapaneseAccentFeatureExtractor(
      const JapaneseAccentFeatureExtractorData* data,
      const counter_suffix::SuffixWordVerbalizer* suffix_word_verbalizer);
  explicit JapaneseAccentFeatureExtractor(
      const subako_nlp::BaseFeatureIndexer* feature_indexer,
      const JapaneseAccentFeatureExtractorConfig* config,
      const counter_suffix::SuffixWordVerbalizer* suffix_word_verbalizer);
  virtual ~JapaneseAccentFeatureExtractor();

  virtual absl::Status PopulateAccentLabelFeatures(
      JapaneseLatticeMecari* lattice,
      const std::vector<JapaneseNodeMecari*>& nodes) const;

  const subako_nlp::BaseFeatureIndexer* indexer() const {
    return feature_indexer_;
  }

  using EdgeFeatures = absl::InlinedVector<std::string, 8>;

  // Keihan-type lexical accent transition features (`KL:`) are extracted only
  // for Keihan-type models (`accent_system`).
  static void ExtractEdgeFeatures(
      const BaseJapaneseSubNode& from_subnode, JapaneseAccentState from_state,
      const BaseJapaneseSubNode& to_subnode, JapaneseAccentState to_state,
      EdgeFeatures& edge_features,
      AccentSystem accent_system = AccentSystem::kTokyo);

  template <typename NodeT>
  static void ExtractEdgeFeatures(
      const SubNodesIterator<NodeT* const>& from_it,
      JapaneseAccentState from_state,
      const SubNodesIterator<NodeT* const>& to_it, JapaneseAccentState to_state,
      EdgeFeatures& edge_features,
      AccentSystem accent_system = AccentSystem::kTokyo) {
    ExtractEdgeFeatures(*from_it, from_state, *to_it, to_state, edge_features,
                        accent_system);
  }

  // Computes the total linear model score for an edge transition without
  // allocating intermediate feature strings.
  float ScoreEdge(const BaseJapaneseSubNode& from_subnode,
                  size_t from_mora_count, JapaneseAccentState from_state,
                  const BaseJapaneseSubNode& to_subnode, size_t to_mora_count,
                  JapaneseAccentState to_state) const;

  const JapaneseAccentFeatureExtractorConfig* config() const { return config_; }

  // The pitch accent system of the model (`config()->accent_system()`).
  // Tokyo-type when there is no config or the config has no `accent_system`.
  AccentSystem accent_system() const {
    return config_ == nullptr
               ? AccentSystem::kTokyo
               : AccentSystemFromConfigValue(config_->accent_system());
  }

  virtual absl::Status status() const { return feature_indexer_->status(); }

  void set_feature_indexer(const subako_nlp::BaseFeatureIndexer* indexer);

  bool collect_only() const { return collect_only_; }
  void set_collect_only(bool collect_only) { collect_only_ = collect_only; }

  // NOTE: Private, exposed for `JapaneseAnalyzerWithLinearAccentScorerForTrain`
  // only.
  //
  // Allocates `NumRegularStatesForMoraCount(num_moras)` (`4 * (num_moras + 1)`)
  // feature vectors for the subnode, indexed by the dense candidate index
  // `EncodeAccentLabel(phrase_start, type, low_onset)`.
  //
  // There are `num_moras + 1` possible pitch accent positions, where position
  // `0` indicates no down-pitch. For each position there are 4 candidates
  // (`phrase_start` x `low_onset`). Which candidates are allowed depends on
  // `begin_rule` and `accent_system`:
  // - Tokyo-type: low-onset candidates are not allowed, and the down-pitch
  //   cannot fall on ん, ー or っ (`IsPossibleDownPitchMora()`).
  // - Keihan-type: low-onset candidates are allowed except a phrase start
  //   with the down-pitch on its first mora (L1 does not exist), and the
  //   down-pitch may fall on any mora.
  static absl::Status InitFeatureVectors(
      absl::Span<const absl::string_view> moras,
      JapaneseAccentPhraseBeginRule begin_rule, JapaneseLatticeMecari* lattice,
      JapaneseNodeMecari::value_type* subnode,
      AccentSystem accent_system = AccentSystem::kTokyo);

 private:
  struct EdgeWeightCache;

  std::unique_ptr<EdgeWeightCache> BuildEdgeWeightCache() const;
  float ScoreFeature(absl::string_view key) const;

  absl::Status PopulateNodeAccentLabelFeatures(
      JapaneseLatticeMecari* lattice,
      const std::vector<JapaneseNodeMecari*>& nodes, std::size_t index,
      std::size_t question_node_index,
      JapaneseAccentPhraseBeginRuleIterator* begin_rule_iterator,
      std::string* key_buf) const;

  std::unique_ptr<subako_nlp::FeatureIndexer> owned_feature_indexer_;
  const subako_nlp::BaseFeatureIndexer* feature_indexer_ = nullptr;
  const JapaneseAccentFeatureExtractorConfig* config_ = nullptr;
  const counter_suffix::SuffixWordVerbalizer* suffix_word_verbalizer_ = nullptr;
  std::unique_ptr<EdgeWeightCache> edge_weight_cache_;
  bool collect_only_ = false;
};

// Visible for testing.
namespace internal {

// Appends the prefix of the node (accent label) feature keys of the dense
// candidate index `index` of a subnode with `num_moras` moras to `key`, e.g.
// "AL:^0:", "AL:-2:". Low-onset candidates (Keihan only) get an "L" after the
// optional "^", e.g. "AL:^L0:"; Tokyo-type keys are unchanged.
void AppendAccentLabelFeatureKeyPrefix(std::uint8_t index, int num_moras,
                                       std::string* key);

inline absl::string_view PronValue(
    const JapaneseNodeMecari::value_type& subnode) {
  return absl::StartsWith(subnode.pron(), kAnySil) ? kAnySil : subnode.pron();
}

template <std::size_t N, typename Fn, typename RangeType>
std::array<absl::string_view, N> GetSubNodesRangeValues(const RangeType& range,
                                                        Fn&& fn) {
  std::array<absl::string_view, N> result;
  std::size_t count = 0;
  for (auto it = range.begin(); it != range.end(); ++it) {
    const auto& node = it.node();
    const auto& subnode = *it;
    result[count++] = fn(node, subnode);
    if (count == N) break;
  }
  while (count != N) result[count++] = kAnySil;
  return result;
}

template <std::size_t N, typename RangeType>
std::array<absl::string_view, N> GetSubNodesRangePronValues(
    const RangeType& range) {
  return GetSubNodesRangeValues<N>(
      range,
      [](const auto& node, const auto& subnode) { return PronValue(subnode); });
}

template <std::size_t N, typename RangeType>
std::array<absl::string_view, N> GetSubNodesRangeSpellingValues(
    const RangeType& range) {
  return GetSubNodesRangeValues<N>(
      range, [](const auto& node, const auto& subnode) {
        return GetJapaneseSubNodeSpellingOrPron(node, subnode);
      });
}

}  // namespace internal

template <std::size_t N>
std::array<absl::string_view, N> GetLeftSurfaces(
    const std::vector<JapaneseNodeMecari*>& nodes, std::size_t node_index) {
  std::array<absl::string_view, N> result;
  const std::size_t len = std::min(node_index, N);
  for (std::size_t i = 0; i < len; ++i)
    result[i] = nodes[node_index - i - 1]->surface();
  for (std::size_t i = len; i < N; ++i) result[i] = "";
  return result;
}

template <std::size_t N>
std::array<absl::string_view, N> GetRightSurfaces(
    const std::vector<JapaneseNodeMecari*>& nodes, std::size_t node_index) {
  std::array<absl::string_view, N> result;
  const std::size_t len = std::min(nodes.size() - node_index - 1, N);
  for (std::size_t i = 0; i < len; ++i)
    result[i] = nodes[node_index + i + 1]->surface();
  for (std::size_t i = len; i < N; ++i) result[i] = "";
  return result;
}

template <std::size_t N>
std::array<absl::string_view, N> GetLeftProns(
    const std::vector<JapaneseNodeMecari*>& nodes, std::size_t node_index,
    std::size_t subnode_index) {
  return internal::GetSubNodesRangePronValues<N>(MakeReverseSubNodesRange(
      absl::MakeSpan(nodes).subspan(0, node_index + 1), 0, subnode_index));
}

template <std::size_t N>
std::array<absl::string_view, N> GetRightProns(
    const std::vector<JapaneseNodeMecari*>& nodes, std::size_t node_index,
    std::size_t subnode_index) {
  NextSubNode(absl::MakeSpan(nodes), &node_index, &subnode_index);
  return internal::GetSubNodesRangePronValues<N>(MakeSubNodesRange(
      absl::MakeSpan(nodes).subspan(node_index), subnode_index));
}

template <std::size_t N>
std::array<absl::string_view, N> GetLeftSubnodeSpellings(
    const std::vector<JapaneseNodeMecari*>& nodes, std::size_t node_index,
    std::size_t subnode_index) {
  return internal::GetSubNodesRangeSpellingValues<N>(MakeReverseSubNodesRange(
      absl::MakeSpan(nodes).subspan(0, node_index + 1), 0, subnode_index));
}

template <std::size_t N>
std::array<absl::string_view, N> GetRightSubnodeSpellings(
    const std::vector<JapaneseNodeMecari*>& nodes, std::size_t node_index,
    std::size_t subnode_index) {
  NextSubNode(absl::MakeSpan(nodes), &node_index, &subnode_index);
  return internal::GetSubNodesRangeSpellingValues<N>(MakeSubNodesRange(
      absl::MakeSpan(nodes).subspan(node_index), subnode_index));
}

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_JAPANESE_ACCENT_FEATURE_EXTRACTOR_H_
