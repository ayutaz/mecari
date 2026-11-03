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

#ifndef MECARI_PITCH_ACCENT_JAPANESE_LINEAR_ACCENT_DIAGNOSTICS_H_
#define MECARI_PITCH_ACCENT_JAPANESE_LINEAR_ACCENT_DIAGNOSTICS_H_

#include <string>

#include "subako_nlp/structured_perceptron/feature.h"

namespace mecari {

std::string AccentFeaturesAndScoresDiagnostics(
    const subako_nlp::DebugFeatureVector& dfvec);

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_JAPANESE_LINEAR_ACCENT_DIAGNOSTICS_H_
