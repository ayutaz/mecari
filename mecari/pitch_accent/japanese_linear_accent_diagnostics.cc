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

#include "mecari/pitch_accent/japanese_linear_accent_diagnostics.h"

#include <string>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "subako_nlp/structured_perceptron/feature.h"

namespace mecari {

std::string AccentFeaturesAndScoresDiagnostics(
    const subako_nlp::DebugFeatureVector& dfvec) {
  std::string result;
  if (dfvec.empty()) return result;

  // Sort by score and skip unindexed features.
  std::vector<int> order;
  order.reserve(dfvec.size());
  for (int i = 0; i < dfvec.size(); ++i) {
    if (dfvec[i].index != subako_nlp::IndexedFloatFeature::kInvalidIndex) {
      order.push_back(i);
    }
  }
  if (order.empty()) return result;
  absl::c_sort(order,
               [&](int a, int b) { return dfvec[b].score < dfvec[a].score; });

  const auto debug_feature = [&](const subako_nlp::DebugFeature& df) {
    absl::StrAppendFormat(&result, "%.2f\t%s\t%s\t%d", df.score, df.key,
                          absl::StrCat(df.value), df.index);
  };
  for (int i = 0; i < order.size() - 1; ++i) {
    debug_feature(dfvec[order[i]]);
    result += '\n';
  }
  debug_feature(dfvec[order.back()]);
  return result;
}

}  // namespace mecari
