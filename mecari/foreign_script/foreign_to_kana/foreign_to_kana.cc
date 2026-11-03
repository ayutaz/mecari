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

#include "mecari/foreign_script/foreign_to_kana/foreign_to_kana.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "absl/base/nullability.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "flatbuffers/buffer.h"
#include "mecari/foreign_script/foreign_to_kana/foreign_to_kana_model_data.lite.fbs.h"
#include "mecari/foreign_script/foreign_to_kana/g2p_feature_extractor.h"
#include "mecari/foreign_script/foreign_to_kana/g2p_lattice.h"
#include "mecari/foreign_script/foreign_to_kana/lattice_populator.h"
#include "mecari/foreign_script/foreign_to_kana/romaji_to_kana.h"
#include "mecari/foreign_script/foreign_to_kana/vocabulary/g2p_vocabulary.h"
#include "mecari/foreign_script/foreign_to_kana/vocabulary/g2p_vocabulary.lite.fbs.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.h"
#include "subako_nlp/text_lattice/viterbi_decoder.h"
#include "subako_nlp/unicode/grapheme_clusters.h"
#include "subako_nlp/unicode/utf8_fold_case.h"
#include "subako_nlp/unicode/utf8_normalize.h"

namespace mecari::foreign_to_kana {

absl::StatusOr<std::string> NormalizeSurface(absl::string_view input) {
  std::string result;
  ABSL_RETURN_IF_ERROR(subako_nlp::Utf8FoldCase(input, result));
  ABSL_RETURN_IF_ERROR(subako_nlp::Utf8NormalizeToNFC(&result));
  return result;
}

ForeignToKanaConverter::ForeignToKanaConverter(
    std::unique_ptr<subako_nlp::FeatureIndexer> feature_indexer,
    G2PVocabulary vocabulary, const ForeignToKanaModelData* model_data,
    std::vector<float>&& grapheme_edge_weights)
    : feature_indexer_(std::move(feature_indexer)),
      vocabulary_(std::move(vocabulary)),
      model_data_(model_data),
      grapheme_edge_weights_(std::move(grapheme_edge_weights)) {}

// static
absl::StatusOr<ForeignToKanaConverter> ForeignToKanaConverter::Create(
    const void* absl_nonnull data) {
  if (!ForeignToKanaModelDataBufferHasIdentifier(data)) {
    return absl::InvalidArgumentError(
        "Model data is missing the correct identifier");
  }
  return Create(GetForeignToKanaModelData(data));
}

// static
absl::StatusOr<ForeignToKanaConverter> ForeignToKanaConverter::Create(
    const ForeignToKanaModelData* absl_nonnull model_data) {
  if (model_data == nullptr) {
    return absl::InvalidArgumentError("model_data must not be null");
  }

  auto feature_indexer = subako_nlp::FeatureIndexer::New(
      model_data->feature_indexer_nested_root());
  if (!feature_indexer) {
    return absl::InternalError("Failed to create FeatureIndexer");
  }
  ABSL_RETURN_IF_ERROR(feature_indexer->status());

  const auto* vocab_bytes = model_data->vocabulary();
  if (vocab_bytes == nullptr) {
    return absl::InternalError("Vocabulary missing in model");
  }
  const auto* vocab_fb =
      flatbuffers::GetRoot<G2PVocabularyFb>(vocab_bytes->data());
  ABSL_ASSIGN_OR_RETURN(auto lexicon, G2PVocabulary::From(vocab_fb));

  const uint32_t num_graphemes = lexicon.num_spellings();

  std::vector<subako_nlp::IndexedFloatFeature::IndexType> grapheme_edge_ids;
  EdgeScorer::PrecomputeGraphemeEdgeFeatureIds(*feature_indexer, num_graphemes,
                                               grapheme_edge_ids);

  std::vector<float> grapheme_edge_weights;
  grapheme_edge_weights.reserve(grapheme_edge_ids.size());
  for (auto id : grapheme_edge_ids) {
    grapheme_edge_weights.push_back(
        id != subako_nlp::IndexedFloatFeature::kInvalidIndex
            ? feature_indexer->GetWeight(id)
            : 0.0f);
  }

  return ForeignToKanaConverter(std::move(feature_indexer), std::move(lexicon),
                                model_data, std::move(grapheme_edge_weights));
}

absl::StatusOr<std::vector<WordResult>> ForeignToKanaConverter::Convert(
    absl::string_view text) const {
  std::vector<WordResult> results;
  for (absl::string_view token :
       absl::StrSplit(text, absl::ByAnyChar(" \t"), absl::SkipEmpty())) {
    WordResult& result = results.emplace_back();
    result.surface = std::string(token);
    result.hiragana = ConvertToken(token);
  }
  return results;
}

absl::Status ForeignToKanaConverter::PopulateAndScoreLattice(
    G2PLattice& lattice, absl::string_view normalized_token,
    absl::Span<const absl::string_view> grapheme_clusters, bool debug,
    bool include_all_in_debug) const {
  ABSL_RETURN_IF_ERROR(PopulateLattice(lattice, normalized_token,
                                       grapheme_clusters, vocabulary_));
  lattice.AllocateFeatureVectors(debug);
  feature_extractor_.PopulateFeatures(grapheme_clusters, *feature_indexer_,
                                      &lattice, debug, include_all_in_debug);
  for (G2PNode& node : lattice.each_begin_node()) {
    node.score = feature_indexer_->Dot(*node.feature_vector);
  }
  return absl::OkStatus();
}

std::vector<G2PNode*> ForeignToKanaConverter::Decode(
    G2PLattice& lattice) const {
  DirectEdgeScorer edge_scorer{grapheme_edge_weights_,
                               vocabulary_.num_spellings()};
  return subako_nlp::TextLatticeViterbiDecoder<G2PLattice>::
      DecodeWithConstrainedSearch(lattice, edge_scorer, RomajiPrefix(),
                                  G2PPathConstraintTransition<G2PNode>,
                                  G2PPathConstraintSatisfied);
}

absl::StatusOr<std::string> ForeignToKanaConverter::ConvertToken(
    absl::string_view token) const {
  ABSL_ASSIGN_OR_RETURN(std::string normalized_token, NormalizeSurface(token));
  ABSL_ASSIGN_OR_RETURN(const std::vector<absl::string_view> grapheme_clusters,
                        subako_nlp::SplitGraphemeClusters(normalized_token));

  if (grapheme_clusters.empty()) {
    return absl::InvalidArgumentError("Empty grapheme clusters");
  }

  G2PLattice lattice;
  ABSL_RETURN_IF_ERROR(PopulateAndScoreLattice(
      lattice, normalized_token, grapheme_clusters, /*debug=*/false));

  // Unconstrained decoding is much faster and produces a valid romaji
  // sequence the vast majority of the time, so we try it first, and only try
  // constrained decoding if the unconstrained decoding produced an invalid
  // romaji sequence.
  std::vector<G2PNode*> path;
  DirectEdgeScorer edge_scorer{grapheme_edge_weights_,
                               vocabulary_.num_spellings()};
  path = subako_nlp::TextLatticeViterbiDecoder<G2PLattice>::Decode(lattice,
                                                                   edge_scorer);
  if (path.empty()) {
    return absl::NotFoundError(absl::StrCat("No path found for ", token));
  }
  if (absl::StatusOr<std::string> result =
          RomajiToHiragana(GetRomajiFromPath(path));
      result.ok()) {
    return result;
  }

  // Unconstrained decoding failed to produce a valid romaji sequence, so we
  // try constrained decoding.
  path = Decode(lattice);
  if (path.empty()) {
    return absl::NotFoundError(absl::StrCat("No path found for ", token));
  }

  // Concatenate morae from the winning path (skip BOS/EOS).
  return RomajiToHiragana(GetRomajiFromPath(path));
}

}  // namespace mecari::foreign_to_kana
