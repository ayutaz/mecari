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

#ifndef MECARI_PITCH_ACCENT_JAPANESE_ANALYZER_WITH_LINEAR_ACCENT_SCORER_H_
#define MECARI_PITCH_ACCENT_JAPANESE_ANALYZER_WITH_LINEAR_ACCENT_SCORER_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include "absl/container/inlined_vector.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/types/span.h"
#include "gloop/util/gtl/unique_array.h"
#include "gloop/util/status/ret_check.h"
#include "mecari/analyzer_diagnostics.h"
#include "mecari/base_japanese_analyzer.h"
#include "mecari/japanese_lattice_populator_resources.h"
#include "mecari/japanese_moras.h"
#include "mecari/pitch_accent/accent_label.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor_config.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "mecari/pitch_accent/japanese_accent_state.h"
#include "mecari/subnodes_iterator.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.h"

namespace mecari {

// Advances `it` past any subnodes with accent_label == nullptr or those
// with an empty feature vectors list (null/transparent subnodes).
//
// If any null subnodes were skipped, `first_null` and `last_null` are set to
// the iterators for the first and last skipped null subnode respectively.
// Otherwise they are left unchanged.
//
// Returns true if any null subnodes were skipped.
template <typename Iter>
bool AdvanceToNextLabeledSubnode(Iter& it, const Iter& end, Iter* first_null,
                                 Iter* last_null) {
  bool skipped = false;
  while (it != end && ((*it).accent_label == nullptr ||
                       (*it).accent_label->feature_vectors_size() == 0)) {
    if (!skipped) *first_null = it;
    *last_null = it;
    skipped = true;
    ++it;
  }
  return skipped;
}

// Convenience overload that discards null iterator positions.
template <typename Iter>
void SkipSubnodesWithoutAccentLabel(Iter& it, const Iter& end) {
  while (it != end && ((*it).accent_label == nullptr ||
                       (*it).accent_label->feature_vectors_size() == 0)) {
    ++it;
  }
}

// A single node in the Viterbi trellis, representing one candidate
// `JapaneseAccentState` hypothesis for a labeled subnode and the best path
// leading to it.
struct AccentViterbiState {
  // Candidate accent state for this subnode.
  JapaneseAccentState state;
  // Highest cumulative score of a valid state sequence ending in `state` at
  // this subnode (sum of node and edge scores along the path).
  float score;
  // Backpointer: index in the previous subnode's `AccentTrellisColumn`
  // (0-based, relative to that column's `offset`) of the predecessor state that
  // achieved `score`, or -1 for the first labeled subnode in the path.
  int best_prev_state_index;

  constexpr bool is_allowed() const { return true; }
};

// Extended Viterbi trellis state used for visualization, recording emission
// details, oracle-allowance flags, and all valid incoming edges.
struct AccentViterbiVizState {
  JapaneseAccentState state;
  float score;
  int best_prev_state_index;
  size_t fv_index;
  float emission_score;
  bool is_allowed_flag;
  bool has_allowed_prev;
  absl::InlinedVector<int, 8> valid_prev_state_indices;

  bool is_allowed() const { return is_allowed_flag; }
};

// Represents one column of the Viterbi trellis, corresponding to a single
// labeled subnode in the path.
//
// A subnode with M moras has up to `4 * (M + 1) + 1` candidate states in its
// column: `NumRegularStatesForMoraCount(M)` (`4 * (M + 1)`) regular
// `(phrase_start, type, low_onset)` states (for `phrase_start` and `low_onset`
// in {false, true} and `type` in [0, M]) plus
// `JapaneseAccentState::AfterDownPitch()`. Only allowed candidates become
// states; Tokyo-type models never allow low-onset candidates, so their columns
// have at most `2 * (M + 1) + 1` states.
//
// Because M varies per subnode, columns have variable sizes. To avoid
// per-subnode heap allocations (e.g., `vector<vector<AccentViterbiState>>`),
// all columns are packed back-to-back into a single flat `states` buffer, and
// each `AccentTrellisColumn` records the `[offset, offset + size)` slice for
// its subnode.
struct AccentTrellisColumn {
  // Start index of this column's states in `states`.
  int offset;
  // Number of candidate states in this column.
  int size;
};

// Extended column descriptor used for visualization, recording pointers to the
// labeled subnode, its parent node, and any preceding skipped null subnodes.
template <typename NodeT>
struct AccentTrellisVizColumn {
  using SubNodeT = typename NodeT::value_type;
  int offset;
  int size;
  const NodeT* node = nullptr;
  const SubNodeT* subnode = nullptr;
  const SubNodeT* first_null = nullptr;
  const SubNodeT* last_null = nullptr;
};

template <typename NodeT, bool kForViz = false>
struct AccentViterbiTrellis {
  using StateT =
      std::conditional_t<kForViz, AccentViterbiVizState, AccentViterbiState>;
  using ColumnT = std::conditional_t<kForViz, AccentTrellisVizColumn<NodeT>,
                                     AccentTrellisColumn>;

  size_t columns_size = 0;
  gtl::UniqueArray<ColumnT> columns;
  gtl::UniqueArray<StateT> states;
  int best_final_state_index = -1;
};

// Builds the pitch accent Viterbi trellis over the labeled subnodes of `nodes`.
//
// When `kForViz` is false (inference and training), only states on
// valid/oracle-allowed paths are materialized in compact 12-byte
// `AccentViterbiState` entries. When `kForViz` is true (visualization),
// `AccentViterbiVizState` and `AccentTrellisVizColumn` are used to retain
// subnode/null-subnode pointers, emission scores, oracle-disallowed states,
// and all valid incoming edges.
template <bool kForViz = false, typename NodePtrT>
absl::StatusOr<AccentViterbiTrellis<
    std::remove_const_t<std::remove_pointer_t<NodePtrT>>, kForViz>>
BuildAccentViterbiTrellis(
    absl::Span<NodePtrT> nodes,
    const JapaneseAccentFeatureExtractor* accent_feature_extractor,
    bool use_oracle_constraints = true, bool apply_margin_bonus = false,
    float margin_bonus = 0.0f) {
  using NodeT = std::remove_const_t<std::remove_pointer_t<NodePtrT>>;
  using SubNodeT = typename NodeT::value_type;
  using TrellisT = AccentViterbiTrellis<NodeT, kForViz>;
  using ColumnT = typename TrellisT::ColumnT;
  using StateT = typename TrellisT::StateT;
  using ::subako_nlp::IndexedFloatFeature;

  constexpr float kBeamWidth = 20.0f;

  TrellisT trellis;
  auto subnodes = MakeSubNodesRange(nodes);
  size_t subnodes_size = 0;
  size_t max_states = 0;
  for (const SubNodeT& subnode : subnodes) {
    if (subnode.accent_label != nullptr &&
        subnode.accent_label->feature_vectors_size() > 0) {
      ++subnodes_size;
      const AccentLabel& accent_label = *subnode.accent_label;
      const size_t num_fvs = accent_label.feature_vectors_size();
      for (size_t i = 0; i < num_fvs; ++i) {
        if (accent_label.is_allowed(i)) {
          // Only the high-onset `(phrase_start=false, type=0)` candidate also
          // yields `AfterDownPitch()` (see `populate_next_col`).
          if (DecodeAccentPhraseStart(i) || DecodeAccentDownPitch(i) > 0 ||
              DecodeAccentLowOnset(i)) {
            max_states += 1;
          } else {
            max_states += 2;
          }
        }
      }
    }
  }
  if (subnodes_size == 0) return trellis;

  const bool has_indexer = accent_feature_extractor != nullptr &&
                           accent_feature_extractor->indexer() != nullptr;
  const bool compute_edge_features =
      has_indexer && accent_feature_extractor->config() != nullptr &&
      accent_feature_extractor->config()->version() >= 2;

  auto get_emission = [&](const SubNodeT& subnode, size_t i) -> float {
    if (!subnode.accent_label->is_allowed(i)) return -1e9f;
    if (has_indexer) {
      float s = accent_feature_extractor->indexer()->Dot(
          subnode.accent_label->feature_vector(i));
      if constexpr (!kForViz) {
        if (apply_margin_bonus && subnode.accent_label->has_oracle_accent() &&
            i !=
                static_cast<size_t>(subnode.accent_label->oracle_index() - 1)) {
          s += margin_bonus;
        }
      }
      return s;
    }
    if constexpr (kForViz) {
      const auto& dfvecs = subnode.accent_label->debug_feature_vectors();
      if (i < dfvecs.size()) {
        float s = 0.0f;
        for (const auto& df : dfvecs[i]) {
          if (df.index != IndexedFloatFeature::kInvalidIndex) {
            s += df.score;
          }
        }
        return s;
      }
    }
    return 0.0f;
  };

  trellis.columns_size = subnodes_size;
  trellis.columns = gtl::MakeUniqueArrayForOverwrite<ColumnT>(subnodes_size);
  trellis.states = gtl::MakeUniqueArrayForOverwrite<StateT>(max_states);
  size_t next_state_idx = 0;

  SubNodesIterator<NodePtrT> it = subnodes.begin();
  const SubNodesIterator<NodePtrT> end = subnodes.end();
  // first_null/last_null track the boundary null subnodes between the
  // previous and current labeled subnode (from the most recent skip).
  SubNodesIterator<NodePtrT> first_null = end;
  SubNodesIterator<NodePtrT> last_null = end;
  bool prev_had_nulls =
      AdvanceToNextLabeledSubnode(it, end, &first_null, &last_null);

  SubNodesIterator<NodePtrT> prev_it = end;
  size_t prev_mora_count = 0;
  for (size_t subnode_idx = 0; it != end; ++subnode_idx) {
    const SubNodeT& subnode = *it;
    if constexpr (kForViz) {
      if (has_indexer && subnode.accent_label->has_debug()) {
        subnode.accent_label->PopulateDebugFeatureScores(
            *accent_feature_extractor->indexer());
      }
    }
    const size_t curr_mora_count = LengthInMora(subnode.pron());
    const AccentLabel& accent_label = *subnode.accent_label;
    const size_t num_fvs = accent_label.feature_vectors_size();

    const int col_offset = next_state_idx;
    const bool has_oracle_constraint =
        use_oracle_constraints && accent_label.has_oracle_accent();
    const size_t oracle_fv_index =
        has_oracle_constraint
            ? static_cast<size_t>(accent_label.oracle_index() - 1)
            : 0;
    const auto matches_oracle = [&](size_t i) {
      return !has_oracle_constraint || i == oracle_fv_index;
    };
    const auto is_candidate_allowed = [&](size_t i, bool restrict_to_oracle) {
      if (!accent_label.is_allowed(i)) return false;
      if (restrict_to_oracle) {
        return i == oracle_fv_index;
      }
      return true;
    };

    if (prev_it == end) {
      auto append_initial_state = [&](JapaneseAccentState state,
                                      size_t fv_index, float em) {
        if constexpr (!kForViz) {
          trellis.states[next_state_idx++] = {state, em, -1};
        } else {
          trellis.states[next_state_idx++] = {
              .state = state,
              .score = em,
              .best_prev_state_index = -1,
              .fv_index = fv_index,
              .emission_score = em,
              .is_allowed_flag = matches_oracle(fv_index),
              .has_allowed_prev = true,
              .valid_prev_state_indices = {},
          };
        }
      };

      auto populate_first_col = [&](bool restrict_to_oracle) {
        for (size_t i = 0; i < num_fvs; ++i) {
          if (is_candidate_allowed(i, restrict_to_oracle) &&
              DecodeAccentPhraseStart(i)) {
            float em = get_emission(subnode, i);
            const JapaneseAccentState state(DecodeAccentLabel(i));
            append_initial_state(state, i, em);
          }
        }
        const bool need_non_phrase_start =
            next_state_idx == static_cast<size_t>(col_offset) ||
            (kForViz && has_oracle_constraint &&
             !DecodeAccentPhraseStart(oracle_fv_index) &&
             oracle_fv_index < num_fvs &&
             accent_label.is_allowed(oracle_fv_index));
        if (need_non_phrase_start) {
          const bool col_was_empty =
              (next_state_idx == static_cast<size_t>(col_offset));
          for (size_t i = 0; i < num_fvs; ++i) {
            if (is_candidate_allowed(i, restrict_to_oracle) &&
                (col_was_empty || !DecodeAccentPhraseStart(i))) {
              float em = get_emission(subnode, i);
              const JapaneseAccentState state(DecodeAccentLabel(i));
              append_initial_state(state, i, em);
            }
          }
        }
      };

      if constexpr (!kForViz) {
        populate_first_col(has_oracle_constraint);
        if (next_state_idx == static_cast<size_t>(col_offset) &&
            has_oracle_constraint) {
          populate_first_col(/*restrict_to_oracle=*/false);
        }
      } else {
        populate_first_col(/*restrict_to_oracle=*/false);
        bool any_allowed = false;
        for (size_t s = col_offset; s < next_state_idx; ++s) {
          if (trellis.states[s].is_allowed()) any_allowed = true;
        }
        if (!any_allowed) {
          for (size_t s = col_offset; s < next_state_idx; ++s) {
            trellis.states[s].is_allowed_flag = true;
          }
        }
      }
    } else {
      const int prev_col_offset = trellis.columns[subnode_idx - 1].offset;
      const int prev_col_size = trellis.columns[subnode_idx - 1].size;

      float max_allowed_prev_score =
          kForViz ? -1e9f : trellis.states[prev_col_offset].score;
      [[maybe_unused]] float max_any_prev_score =
          trellis.states[prev_col_offset].score;
      for (int prev_idx = 0; prev_idx < prev_col_size; ++prev_idx) {
        const StateT& prev_state = trellis.states[prev_col_offset + prev_idx];
        if constexpr (kForViz) {
          if (prev_state.score > max_any_prev_score) {
            max_any_prev_score = prev_state.score;
          }
        }
        if (prev_state.is_allowed() &&
            prev_state.score > max_allowed_prev_score) {
          max_allowed_prev_score = prev_state.score;
        }
      }

      size_t first_null_mora_count = 0;
      size_t last_null_mora_count = 0;
      absl::InlinedVector<std::optional<float>, 16> to_null_scores;
      if (compute_edge_features && prev_had_nulls) {
        first_null_mora_count = LengthInMora(first_null->pron());
        last_null_mora_count = (first_null == last_null)
                                   ? first_null_mora_count
                                   : LengthInMora(last_null->pron());
        to_null_scores.resize(prev_col_size);
      }

      auto populate_next_col = [&](bool restrict_to_oracle) {
        for (size_t i = 0; i < num_fvs; ++i) {
          if (!is_candidate_allowed(i, restrict_to_oracle)) continue;
          const JapaneseAccentLabel label = DecodeAccentLabel(i);
          const float em = get_emission(subnode, i);

          auto add_state = [&](bool is_after) {
            const JapaneseAccentState state(label, is_after);
            float best_allowed_score = -1e9f;
            int best_allowed_prev_idx = -1;
            [[maybe_unused]] float best_any_score = -1e9f;
            [[maybe_unused]] int best_any_prev_idx = -1;
            [[maybe_unused]] absl::InlinedVector<int, 8> valid_prev_indices;
            std::optional<float> from_null_score;

            for (int prev_idx = 0; prev_idx < prev_col_size; ++prev_idx) {
              const StateT& prev_state =
                  trellis.states[prev_col_offset + prev_idx];
              if (!prev_state.state.CanTransitionTo(state)) {
                continue;
              }
              const bool in_allowed_beam =
                  prev_state.is_allowed() &&
                  ((has_oracle_constraint && i == oracle_fv_index) ||
                   prev_state.score >= max_allowed_prev_score - kBeamWidth);
              if constexpr (!kForViz) {
                if (!in_allowed_beam) continue;
              } else {
                const bool in_any_beam =
                    prev_state.score >= max_any_prev_score - kBeamWidth;
                if (!in_allowed_beam && !in_any_beam) continue;
              }

              float edge_feature_scores = 0.0f;
              if (compute_edge_features) {
                if (!prev_had_nulls) {
                  // Adjacent labeled subnodes: compute a→b edge features.
                  edge_feature_scores = accent_feature_extractor->ScoreEdge(
                      *prev_it, prev_mora_count, prev_state.state, subnode,
                      curr_mora_count, state);
                } else {
                  // Null subnodes intervene: compute a→null[0] and
                  // null[-1]→b edge features instead.
                  if (!to_null_scores[prev_idx].has_value()) {
                    to_null_scores[prev_idx] =
                        accent_feature_extractor->ScoreEdge(
                            *prev_it, prev_mora_count, prev_state.state,
                            *first_null, first_null_mora_count,
                            JapaneseAccentState::Null());
                  }
                  if (!from_null_score.has_value()) {
                    from_null_score = accent_feature_extractor->ScoreEdge(
                        *last_null, last_null_mora_count,
                        JapaneseAccentState::Null(), subnode, curr_mora_count,
                        state);
                  }
                  edge_feature_scores =
                      *to_null_scores[prev_idx] + *from_null_score;
                }
              }

              const float cand = prev_state.score + edge_feature_scores + em;
              if (in_allowed_beam &&
                  (best_allowed_prev_idx == -1 || cand > best_allowed_score)) {
                best_allowed_score = cand;
                best_allowed_prev_idx = prev_idx;
              }
              if constexpr (kForViz) {
                if (best_any_prev_idx == -1 || cand > best_any_score) {
                  best_any_score = cand;
                  best_any_prev_idx = prev_idx;
                }
                valid_prev_indices.push_back(prev_idx);
              }
            }

            if constexpr (!kForViz) {
              if (best_allowed_prev_idx != -1) {
                trellis.states[next_state_idx++] = {state, best_allowed_score,
                                                    best_allowed_prev_idx};
              }
            } else {
              if (best_any_prev_idx != -1) {
                const bool has_allowed_prev = (best_allowed_prev_idx != -1);
                trellis.states[next_state_idx++] = {
                    .state = state,
                    .score =
                        has_allowed_prev ? best_allowed_score : best_any_score,
                    .best_prev_state_index = has_allowed_prev
                                                 ? best_allowed_prev_idx
                                                 : best_any_prev_idx,
                    .fv_index = i,
                    .emission_score = em,
                    .is_allowed_flag = has_allowed_prev && matches_oracle(i),
                    .has_allowed_prev = has_allowed_prev,
                    .valid_prev_state_indices = std::move(valid_prev_indices),
                };
              }
            }
          };

          // `(phrase_start=false, type=0)` may also follow a down-pitch in the
          // same phrase (`AfterDownPitch()`). `AfterDownPitch()` has no
          // register, so it is materialized only from the high-onset candidate
          // to avoid a duplicate state.
          if (label.phrase_start || label.type > 0 || label.low_onset) {
            add_state(false);
          } else {
            add_state(false);
            add_state(true);
          }
        }
      };

      if constexpr (!kForViz) {
        populate_next_col(has_oracle_constraint);
        if (next_state_idx == static_cast<size_t>(col_offset) &&
            has_oracle_constraint) {
          populate_next_col(/*restrict_to_oracle=*/false);
        }
      } else {
        populate_next_col(/*restrict_to_oracle=*/false);
        bool any_allowed = false;
        for (size_t s = col_offset; s < next_state_idx; ++s) {
          if (trellis.states[s].is_allowed()) any_allowed = true;
        }
        if (!any_allowed) {
          for (size_t s = col_offset; s < next_state_idx; ++s) {
            if (trellis.states[s].has_allowed_prev) {
              trellis.states[s].is_allowed_flag = true;
            }
          }
        }
      }
    }

    if constexpr (kForViz) {
      if (next_state_idx == static_cast<size_t>(col_offset)) {
        trellis.columns_size = 0;
        return trellis;
      }
      trellis.columns[subnode_idx] = {
          .offset = col_offset,
          .size = static_cast<int>(next_state_idx - col_offset),
          .node = &it.node(),
          .subnode = &subnode,
          .first_null =
              (prev_it != end && prev_had_nulls) ? &*first_null : nullptr,
          .last_null =
              (prev_it != end && prev_had_nulls) ? &*last_null : nullptr,
      };
    } else {
      // Every subnode has (phrase_start=false, type=0) as a valid label,
      // which is reachable from any predecessor state, so the trellis
      // should never be empty here.
      RET_CHECK(next_state_idx > static_cast<size_t>(col_offset));
      trellis.columns[subnode_idx] = {
          col_offset, static_cast<int>(next_state_idx - col_offset)};
    }
    prev_it = it;
    prev_mora_count = curr_mora_count;
    first_null = last_null = end;
    ++it;
    prev_had_nulls =
        AdvanceToNextLabeledSubnode(it, end, &first_null, &last_null);
  }

  float best_final_score = -1e9f;
  int best_final_idx = -1;
  const size_t last_idx = subnodes_size - 1;
  const int last_col_offset = trellis.columns[last_idx].offset;
  const int last_col_size = trellis.columns[last_idx].size;
  for (int i = 0; i < last_col_size; ++i) {
    const StateT& state = trellis.states[last_col_offset + i];
    if (!state.is_allowed()) continue;
    if (best_final_idx == -1 || state.score > best_final_score) {
      best_final_score = state.score;
      best_final_idx = i;
    }
  }
  trellis.best_final_state_index = best_final_idx;
  return trellis;
}

template <typename LatticeT>
class JapaneseAnalyzerWithLinearAccentScorer
    : public virtual BaseJapaneseAnalyzer<LatticeT> {
 public:
  using typename BaseJapaneseAnalyzer<LatticeT>::NodeT;
  using SubNodeT = typename NodeT::value_type;

  JapaneseAnalyzerWithLinearAccentScorer(
      JapaneseLatticePopulatorResources japanese_lattice_populator_resources,
      JapaneseAccentFeatureExtractor owned_japanese_accent_feature_extractor)
      : BaseJapaneseAnalyzer<LatticeT>(japanese_lattice_populator_resources),
        owned_accent_feature_extractor_(
            std::move(owned_japanese_accent_feature_extractor)),
        accent_feature_extractor_(&*owned_accent_feature_extractor_) {}
  JapaneseAnalyzerWithLinearAccentScorer(
      JapaneseLatticePopulatorResources japanese_lattice_populator_resources,
      const JapaneseAccentFeatureExtractor* japanese_accent_feature_extractor)
      : BaseJapaneseAnalyzer<LatticeT>(japanese_lattice_populator_resources),
        accent_feature_extractor_(japanese_accent_feature_extractor) {}
  ~JapaneseAnalyzerWithLinearAccentScorer() override = default;

  JapaneseAnalyzerWithLinearAccentScorer(
      JapaneseAnalyzerWithLinearAccentScorer&& other) noexcept
      : BaseJapaneseAnalyzer<LatticeT>(std::move(other)),
        owned_accent_feature_extractor_(
            std::move(other.owned_accent_feature_extractor_)),
        accent_feature_extractor_(other.accent_feature_extractor_) {
    if (owned_accent_feature_extractor_.has_value())
      accent_feature_extractor_ = &*owned_accent_feature_extractor_;
  }

  // Populates pitch accents for the given nodes.
  absl::Status PredictAccents(LatticeT* lattice,
                              const std::vector<NodeT*>& nodes,
                              AnalyzerDiagnostics* diagnostics) const override {
    ABSL_RETURN_IF_ERROR(PopulateAccentLabelFeatures(lattice, nodes));
    ABSL_RETURN_IF_ERROR(this->PredictEachAccent(lattice, nodes, diagnostics));
    return absl::OkStatus();
  }

  // Populate accent label features for each of the given nodes.
  // Visible for training.
  absl::Status PopulateAccentLabelFeatures(
      LatticeT* lattice, const std::vector<NodeT*>& nodes) const {
    RET_CHECK(lattice && lattice->IsAvailable());
    return accent_feature_extractor_->PopulateAccentLabelFeatures(lattice,
                                                                  nodes);
  }

  const subako_nlp::BaseFeatureIndexer* indexer() const {
    return accent_feature_extractor_->indexer();
  }

  const JapaneseAccentFeatureExtractorConfig* config() const {
    return accent_feature_extractor_->config();
  }

  const JapaneseAccentFeatureExtractor* accent_feature_extractor() const {
    return accent_feature_extractor_;
  }

 protected:
  virtual absl::Status PredictEachAccent(
      LatticeT* lattice, const std::vector<NodeT*>& nodes,
      AnalyzerDiagnostics* diagnostics) const {
    return PredictEachAccentWithMarkov(lattice, nodes,
                                       /*use_oracle_constraints=*/true,
                                       /*apply_margin_bonus=*/false, 0.0f);
  }

  absl::Status PredictEachAccentWithMarkov(LatticeT* lattice,
                                           const std::vector<NodeT*>& nodes,
                                           bool use_oracle_constraints,
                                           bool apply_margin_bonus,
                                           float margin_bonus) const {
    ABSL_ASSIGN_OR_RETURN(
        auto trellis,
        BuildAccentViterbiTrellis</*kForViz=*/false>(
            absl::MakeSpan(nodes), accent_feature_extractor_,
            use_oracle_constraints, apply_margin_bonus, margin_bonus));
    if (trellis.columns_size == 0) return absl::OkStatus();

    if (trellis.best_final_state_index != -1) {
      int curr_idx = trellis.best_final_state_index;
      auto reverse_subnodes = MakeReverseSubNodesRange(absl::MakeSpan(nodes));
      ReverseSubNodesIterator<NodeT* const> reverse_it =
          reverse_subnodes.begin();
      const ReverseSubNodesIterator<NodeT* const> reverse_end =
          reverse_subnodes.end();
      SkipSubnodesWithoutAccentLabel(reverse_it, reverse_end);
      for (int subnode_idx = static_cast<int>(trellis.columns_size) - 1;
           subnode_idx >= 0; --subnode_idx) {
        const AccentViterbiState& viterbi_state =
            trellis.states[trellis.columns[subnode_idx].offset + curr_idx];
        SubNodeT& subnode = *reverse_it;
        subnode.accent_label->set_predicted_accent(
            viterbi_state.state.phrase_start(), viterbi_state.state.type(),
            viterbi_state.state.low_onset());
        subnode.accent_label->set_score(viterbi_state.score);
        if (lattice->is_debug()) {
          subnode.accent_label->PopulateDebugFeatureScores(
              *accent_feature_extractor_->indexer());
        }
        curr_idx = viterbi_state.best_prev_state_index;
        ++reverse_it;
        SkipSubnodesWithoutAccentLabel(reverse_it, reverse_end);
      }
    }

    return absl::OkStatus();
  }

  std::optional<JapaneseAccentFeatureExtractor> owned_accent_feature_extractor_;
  const JapaneseAccentFeatureExtractor* accent_feature_extractor_;
};

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_JAPANESE_ANALYZER_WITH_LINEAR_ACCENT_SCORER_H_
