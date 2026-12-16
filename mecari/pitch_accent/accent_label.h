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

#ifndef MECARI_PITCH_ACCENT_ACCENT_LABEL_H_
#define MECARI_PITCH_ACCENT_ACCENT_LABEL_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "absl/base/no_destructor.h"
#include "absl/log/check.h"
#include "absl/types/span.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "subako_nlp/mallocator/mallocator.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.h"

namespace mecari {

// Non-null sentinel used for allowed candidate labels that have zero active
// features, distinguishing them from disallowed labels (which have null data).
inline constexpr subako_nlp::IndexedFloatFeature kAllowedSentinel[1] = {
    {0, 0.0f}};

inline absl::Span<subako_nlp::IndexedFloatFeature> AllowedSentinelSpan() {
  return absl::MakeSpan(
      const_cast<subako_nlp::IndexedFloatFeature*>(kAllowedSentinel), 0);
}

// Debug information for `AccentLabel`.
struct SubNodeLinearAccentLabelDebug {
  void Clear() { debug_feature_vectors.clear(); }

  void PopulateDebugFeatureScores(const subako_nlp::BaseFeatureIndexer& fi);

  std::vector<subako_nlp::DebugFeatureVector> debug_feature_vectors;
};

// TODO: Rename to SubNodeLinearAccentLabel.
class AccentLabel {
 public:
  AccentLabel() = default;

  AccentLabel(const AccentLabel& other)
      : feature_vectors_(other.feature_vectors_),
        debug_(other.debug_ ? std::make_unique<SubNodeLinearAccentLabelDebug>(
                                  *other.debug_)
                            : nullptr),
        score_(other.score_),
        predicted_index_(other.predicted_index_),
        oracle_index_(other.oracle_index_) {}

  AccentLabel& operator=(const AccentLabel& other) {
    if (this != &other) {
      feature_vectors_ = other.feature_vectors_;
      debug_ =
          other.debug_
              ? std::make_unique<SubNodeLinearAccentLabelDebug>(*other.debug_)
              : nullptr;
      score_ = other.score_;
      predicted_index_ = other.predicted_index_;
      oracle_index_ = other.oracle_index_;
    }
    return *this;
  }

  AccentLabel(AccentLabel&&) noexcept = default;
  AccentLabel& operator=(AccentLabel&&) noexcept = default;

  void Clear() {
    oracle_index_ = 0;
    predicted_index_ = 0;
    score_ = 0.0;
    feature_vectors_.clear();
    debug_.reset();
  }

  float score() const { return score_; }

  // Visible for testing.
  void set_score(float score) { score_ = score; }

  int feature_vectors_size() const { return feature_vectors_.size(); }

  // Inverse of `NumRegularStatesForMoraCount()`.
  std::size_t num_moras() const {
    if (feature_vectors_.empty()) return 0;
    return feature_vectors_.size() / 4 - 1;
  }

  std::vector<absl::Span<subako_nlp::IndexedFloatFeature>>*
  mutable_feature_vectors() {
    return &feature_vectors_;
  }

  const std::vector<absl::Span<subako_nlp::IndexedFloatFeature>>&
  feature_vectors() const {
    return feature_vectors_;
  }

  bool is_allowed(int index) const {
    return index >= 0 && index < static_cast<int>(feature_vectors_.size()) &&
           feature_vectors_[index].data() != nullptr;
  }

  bool has_debug() const { return debug_ != nullptr; }
  const SubNodeLinearAccentLabelDebug* debug() const { return debug_.get(); }
  SubNodeLinearAccentLabelDebug* debug() { return debug_.get(); }
  SubNodeLinearAccentLabelDebug* mutable_debug() { return debug_.get(); }

  SubNodeLinearAccentLabelDebug* allocate_debug() {
    if (debug_ == nullptr) {
      debug_ = std::make_unique<SubNodeLinearAccentLabelDebug>();
    }
    return debug_.get();
  }

  std::vector<subako_nlp::DebugFeatureVector>* mutable_debug_feature_vectors() {
    return debug_ != nullptr ? &debug_->debug_feature_vectors : nullptr;
  }

  const std::vector<subako_nlp::DebugFeatureVector>& debug_feature_vectors()
      const {
    static const absl::NoDestructor<std::vector<subako_nlp::DebugFeatureVector>>
        kEmptyVectors;
    return debug_ != nullptr ? debug_->debug_feature_vectors : *kEmptyVectors;
  }

  absl::Span<subako_nlp::IndexedFloatFeature> mutable_feature_vector(
      int index) {
    return is_allowed(index) ? feature_vectors_[index]
                             : absl::Span<subako_nlp::IndexedFloatFeature>();
  }

  absl::Span<const subako_nlp::IndexedFloatFeature> feature_vector(
      int index) const {
    return is_allowed(index)
               ? feature_vectors_[index]
               : absl::Span<const subako_nlp::IndexedFloatFeature>();
  }

  void set_feature_vector(int index,
                          absl::Span<subako_nlp::IndexedFloatFeature> fv) {
    feature_vectors_[index] = fv;
  }

  bool has_nonnull_feature_vectors() const {
    for (const auto& fv : feature_vectors_) {
      if (fv.data() != nullptr) return true;
    }
    return false;
  }

  void PopulatePredictedAccent(const subako_nlp::BaseFeatureIndexer& fi);
  void PopulatePredictedAccentWithMarginBonus(
      const subako_nlp::BaseFeatureIndexer& fi, float margin_bonus);
  void PopulateDebugFeatureScores(const subako_nlp::BaseFeatureIndexer& fi);

  bool has_predicted_accent() const { return predicted_index_ > 0; }
  bool has_oracle_accent() const { return oracle_index_ > 0; }

  std::uint8_t predicted_type() const {
    DCHECK(has_predicted_accent());
    return DecodeAccentDownPitch(predicted_index_ - 1);
  }
  std::uint8_t oracle_type() const {
    DCHECK(has_oracle_accent());
    return DecodeAccentDownPitch(oracle_index_ - 1);
  }

  bool predicted_begin_group() const {
    DCHECK(has_predicted_accent());
    return DecodeAccentPhraseStart(predicted_index_ - 1);
  }
  bool oracle_begin_group() const {
    DCHECK(has_oracle_accent());
    return DecodeAccentPhraseStart(oracle_index_ - 1);
  }

  bool predicted_low_onset() const {
    DCHECK(has_predicted_accent());
    return DecodeAccentLowOnset(predicted_index_ - 1);
  }
  bool oracle_low_onset() const {
    DCHECK(has_oracle_accent());
    return DecodeAccentLowOnset(oracle_index_ - 1);
  }

  void set_predicted_accent(bool begin_group, std::int32_t type,
                            bool low_onset = false) {
    predicted_index_ = EncodeAccentLabel(begin_group, type, low_onset) + 1;
  }
  void set_oracle_accent(bool begin_group, std::int32_t type,
                         bool low_onset = false) {
    oracle_index_ = EncodeAccentLabel(begin_group, type, low_onset) + 1;
  }

  void clear_predicted_type() { predicted_index_ = 0; }
  void clear_oracle_type() { oracle_index_ = 0; }

  std::uint8_t predicted_index() const { return predicted_index_; }
  std::uint8_t oracle_index() const { return oracle_index_; }

  absl::Span<const subako_nlp::IndexedFloatFeature> predicted_feature_vector()
      const {
    return has_predicted_accent() && is_allowed(predicted_index_ - 1)
               ? feature_vectors_[predicted_index_ - 1]
               : absl::Span<const subako_nlp::IndexedFloatFeature>();
  }

  absl::Span<const subako_nlp::IndexedFloatFeature> oracle_feature_vector()
      const {
    return has_oracle_accent() && is_allowed(oracle_index_ - 1)
               ? feature_vectors_[oracle_index_ - 1]
               : predicted_feature_vector();
  }

  std::optional<JapaneseAccentLabel> GetOracleAccent() const {
    if (!has_oracle_accent()) return std::nullopt;
    return JapaneseAccentLabel{oracle_begin_group(), oracle_type(),
                               oracle_low_onset()};
  }

  std::optional<JapaneseAccentLabel> GetPredictedAccent() const {
    if (!has_predicted_accent()) return std::nullopt;
    return JapaneseAccentLabel{predicted_begin_group(), predicted_type(),
                               predicted_low_onset()};
  }

  std::optional<JapaneseAccentLabel> GetAccent() const {
    auto result = GetPredictedAccent();
    if (!result.has_value()) result = GetOracleAccent();
    return result;
  }

  static std::uint8_t decode_type(std::uint8_t index) {
    return DecodeAccentDownPitch(index);
  }

  static bool decode_begin_group(std::uint8_t index) {
    return DecodeAccentPhraseStart(index);
  }

 private:
  std::vector<absl::Span<subako_nlp::IndexedFloatFeature>> feature_vectors_;
  std::unique_ptr<SubNodeLinearAccentLabelDebug> debug_;
  float score_ = 0.0;
  // Encodes `begin_group`, `type` and `low_onset` in a single uint8: the
  // dense candidate index (`EncodeAccentLabel()`) plus one.
  // `zero` value is reserved for undefined.
  std::uint8_t predicted_index_ = 0;
  std::uint8_t oracle_index_ = 0;
};

// Stores oracle and predicted accent in a separate `accent_label` object.
// The caller is responsible for allocating `accent_label`.
struct JapaneseSubNodeAccentLabelData {
  // Linear accent scorer data:
  AccentLabel* accent_label = nullptr;

  const SubNodeLinearAccentLabelDebug* debug() const {
    return accent_label != nullptr ? accent_label->debug() : nullptr;
  }
  SubNodeLinearAccentLabelDebug* debug() {
    return accent_label != nullptr ? accent_label->debug() : nullptr;
  }
  SubNodeLinearAccentLabelDebug* mutable_debug() {
    return accent_label != nullptr ? accent_label->mutable_debug() : nullptr;
  }
  SubNodeLinearAccentLabelDebug* allocate_debug() {
    return accent_label != nullptr ? accent_label->allocate_debug() : nullptr;
  }

  std::optional<JapaneseAccentLabel> oracle_accent() const {
    if (accent_label == nullptr) return std::nullopt;
    return accent_label->GetOracleAccent();
  }

  std::optional<JapaneseAccentLabel> predicted_accent() const {
    if (accent_label == nullptr) return std::nullopt;
    return accent_label->GetPredictedAccent();
  }

  std::optional<JapaneseAccentLabel> accent() const {
    if (accent_label == nullptr) return std::nullopt;
    return accent_label->GetAccent();
  }

  // `accent_label` must not be `nullptr`.
  void set_oracle_accent(bool begin_group, std::uint8_t type,
                         bool low_onset = false) {
    accent_label->set_oracle_accent(begin_group, type, low_onset);
  }

  void allocate_accent_label(
      ::subako_nlp::MAllocatorOf<AccentLabel>* allocator) {
    if (accent_label != nullptr) return;
    accent_label = allocator->New<AccentLabel>();
  }
};

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_ACCENT_LABEL_H_
