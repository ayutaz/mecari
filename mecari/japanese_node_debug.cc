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

#include "mecari/japanese_node_debug.h"

#include <optional>
#include <string>

#include "absl/log/log.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/japanese_moras.h"
#include "mecari/pitch_accent/japanese_accent_label.h"

namespace mecari {
namespace node_debug_internal {

void AppendSubNode(std::string* out, absl::string_view subnode_pron,
                   std::optional<JapaneseAccentLabel> accent) {
  if (accent.has_value() && accent->phrase_start) {
    *out += '^';
    if (accent->low_onset) *out += 'L';  // Keihan-type low-onset register.
  }
  if (accent.has_value() && accent->type > 0) {
    const auto moras = SplitIntoMoras(
        subnode_pron, MoraIterator::kYieldNonMoraAsIndividualCodePoints);
    if (accent->type > moras.size()) {
      LOG(ERROR) << "Invalid accent type " << accent->type
                 << " for a pron with " << moras.size()
                 << " moras: " << absl::StrJoin(moras, " ");
      absl::StrAppend(out, subnode_pron);
      return;
    }
    for (const auto mora : absl::MakeSpan(moras).subspan(0, accent->type))
      absl::StrAppend(out, mora);
    *out += '!';
    for (const auto mora : absl::MakeSpan(moras).subspan(accent->type))
      absl::StrAppend(out, mora);

  } else {
    absl::StrAppend(out, subnode_pron);
  }
}

}  // namespace node_debug_internal
}  // namespace mecari
