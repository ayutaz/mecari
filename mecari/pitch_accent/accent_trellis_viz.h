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

#ifndef MECARI_PITCH_ACCENT_ACCENT_TRELLIS_VIZ_H_
#define MECARI_PITCH_ACCENT_ACCENT_TRELLIS_VIZ_H_

#include <string>

#include "absl/status/statusor.h"
#include "absl/types/span.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor.h"

namespace mecari {

// Converts the pitch accent Viterbi trellis for `nodes` (a path of nodes whose
// accent label features have been populated) to compact JSON format matching
// the <subako-nlp-text-lattice> component schema.
//
// Returns an empty string if `nodes` contains no accent-labeled subnodes.
absl::StatusOr<std::string> AccentTrellisToVizJson(
    absl::Span<const JapaneseNodeMecari* const> nodes,
    const JapaneseAccentFeatureExtractor* accent_feature_extractor);

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_ACCENT_TRELLIS_VIZ_H_
