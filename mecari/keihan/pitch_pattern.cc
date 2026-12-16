// Copyright 2026 The Mecari Keihan fork contributors.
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

#include "mecari/keihan/pitch_pattern.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/types/span.h"

namespace mecari {

// Same as `phrase_pitch(m, low, k)` of the review page
// (tools/keihan/py/src/keihan_tools/eval_sentences.py) for m >= 1, k >= 0.
std::string KeihanPitchPattern(int mora_count, bool low_onset, int type) {
  if (mora_count < 1 || type < 0) return "";
  const int m = mora_count;
  const int k = std::min(type, m);
  if (!low_onset) {
    if (k == 0) return std::string(m, 'H');
    return std::string(k, 'H') + std::string(m - k, 'L');
  }
  if (k == 1) return "";  // L1 does not exist.
  if (k == 0) {
    // The rise comes on the last mora; a 1-mora phrase stays low.
    if (m == 1) return "L";
    return std::string(m - 1, 'L') + "H";
  }
  return std::string(k - 1, 'L') + "H" + std::string(m - k, 'L');
}

absl::StatusOr<std::vector<KeihanPartPitch>> KeihanPhrasePitches(
    absl::Span<const KeihanPitchPart> parts) {
  std::vector<KeihanPartPitch> result(parts.size());

  // Fills the parts [begin, end) of one phrase.
  const auto finish_phrase = [&](size_t begin, size_t end, int length,
                                 bool low_onset, int nucleus) -> absl::Status {
    const std::string pattern = KeihanPitchPattern(length, low_onset, nucleus);
    if (pattern.size() != static_cast<size_t>(length)) {
      return absl::InvalidArgumentError(absl::StrCat(
          "No Keihan-type pitch pattern for a phrase of ", length,
          " moras with low_onset=", low_onset, " and nucleus ", nucleus));
    }
    size_t pos = 0;
    for (size_t i = begin; i < end; ++i) {
      if (!parts[i].has_accent) continue;
      result[i].low_onset = low_onset;
      result[i].pitch = pattern.substr(pos, parts[i].mora_count);
      pos += parts[i].mora_count;
    }
    return absl::OkStatus();
  };

  bool in_phrase = false;
  size_t begin = 0;
  int length = 0;
  bool low_onset = false;
  int nucleus = 0;
  for (size_t i = 0; i < parts.size(); ++i) {
    const KeihanPitchPart& part = parts[i];
    if (!part.has_accent) continue;
    if (part.phrase_start || !in_phrase) {
      if (in_phrase) {
        ABSL_RETURN_IF_ERROR(
            finish_phrase(begin, i, length, low_onset, nucleus));
      }
      in_phrase = true;
      begin = i;
      length = 0;
      low_onset = part.low_onset;
      nucleus = 0;
    }
    if (part.type != 0 && nucleus == 0) nucleus = length + part.type;
    length += part.mora_count;
  }
  if (in_phrase) {
    ABSL_RETURN_IF_ERROR(
        finish_phrase(begin, parts.size(), length, low_onset, nucleus));
  }
  return result;
}

}  // namespace mecari
