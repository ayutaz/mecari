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

#ifndef MECARI_FEATURE_ADDER_H_
#define MECARI_FEATURE_ADDER_H_

#include <cstddef>
#include <string>
#include <utility>

#include "absl/container/inlined_vector.h"
#include "absl/strings/str_cat.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.h"

namespace mecari {

// Adds a feature built from given arguments to the given feature vector and,
// optionally, a debug feature vector.
template <std::size_t kNumInlineFeatures>
class FeatureAdder {
  static constexpr char kNameDelimiter = ':';
  static constexpr char kValuePartDelimiter = '/';

 public:
  // Requires: Arguments except `dfvec` and `fvec` are not `nullptr`.
  FeatureAdder(const subako_nlp::BaseFeatureIndexer* feature_indexer,
               absl::InlinedVector<subako_nlp::IndexedFloatFeature,
                                   kNumInlineFeatures>* fvec,
               subako_nlp::DebugFeatureVector* dfvec, std::string* key_buf)
      : feature_indexer_(feature_indexer),
        fvec_(fvec),
        dfvec_(dfvec),
        buf_(key_buf) {}

  // Adds a feature with a key that is built from name and args like this:
  // "${name}:${args joined with /}"
  template <typename... Args>
  void Add(float w, absl::string_view name, Args&&... args) {
    buf_->clear();
    absl::StrAppend(buf_, name);
    *buf_ += kNameDelimiter;
    AppendJoined(std::forward<Args>(args)...);
    Add(w, std::move(*buf_));
  }

  // Adds a feature with the given key.
  void Add(float w, std::string&& key) {
    const auto id = feature_indexer_->id(key);
    if (id != subako_nlp::IndexedFloatFeature::kInvalidIndex) {
      if (fvec_ != nullptr) {
        fvec_->emplace_back(subako_nlp::IndexedFloatFeature{id, w});
      }
      if (dfvec_ != nullptr) {
        dfvec_->emplace_back(
            subako_nlp::DebugFeature{std::move(key), w, id, 0});
      }
    }
  }

  // Adds a feature with the given key.
  void Add(float w, absl::string_view key) {
    const auto id = feature_indexer_->id(key);
    if (id != subako_nlp::IndexedFloatFeature::kInvalidIndex) {
      if (fvec_ != nullptr) {
        fvec_->emplace_back(subako_nlp::IndexedFloatFeature{id, w});
      }
      if (dfvec_ != nullptr) {
        dfvec_->emplace_back(
            subako_nlp::DebugFeature{std::string(key), w, id, 0});
      }
    }
  }

  void Add(float w, const char* key) { Add(w, absl::string_view(key)); }

  // Adds a feature with the key that is a concatenation of args.
  template <typename... Args>
  void AddRaw(float w, Args&&... args) {
    buf_->clear();
    absl::StrAppend(buf_, std::forward<Args>(args)...);
    Add(w, std::move(*buf_));
  }

 private:
  template <typename Arg, typename... Args>
  void AppendJoined(Arg&& arg, Args&&... args) {
    absl::StrAppend(buf_, std::forward<Arg>(arg));
    (..., (*buf_ += kValuePartDelimiter,
           absl::StrAppend(buf_, std::forward<Args>(args))));
  }

  const subako_nlp::BaseFeatureIndexer* feature_indexer_;
  absl::InlinedVector<subako_nlp::IndexedFloatFeature, kNumInlineFeatures>*
      fvec_;
  subako_nlp::DebugFeatureVector* dfvec_;
  std::string* buf_;
};

// Template deduction guide.
template <std::size_t N>
FeatureAdder(const subako_nlp::BaseFeatureIndexer*,
             absl::InlinedVector<subako_nlp::IndexedFloatFeature, N>*,
             subako_nlp::DebugFeatureVector*, std::string*) -> FeatureAdder<N>;

}  // namespace mecari

#endif  // MECARI_FEATURE_ADDER_H_
