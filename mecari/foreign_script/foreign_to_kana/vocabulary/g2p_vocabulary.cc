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

#include "mecari/foreign_script/foreign_to_kana/vocabulary/g2p_vocabulary.h"

#include <utility>

#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/foreign_script/foreign_to_kana/vocabulary/g2p_vocabulary.lite.fbs.h"
#include "subako_nlp/hamlex/list_offsets.h"
#include "subako_nlp/hamlex/trie.h"

namespace mecari::foreign_to_kana {

G2PVocabulary::G2PVocabulary(subako_nlp::hamlex::Trie&& trie,
                             subako_nlp::hamlex::ListOffsets&& list_offsets,
                             const G2PVocabularyFb* fb)
    : trie_(std::move(trie)), list_offsets_(std::move(list_offsets)), fb_(fb) {}

absl::StatusOr<G2PVocabulary> G2PVocabulary::From(const G2PVocabularyFb* fb) {
  if (fb == nullptr) {
    return absl::InvalidArgumentError("Null G2PVocabularyFb");
  }
  if (fb->trie_data() == nullptr) {
    return absl::InvalidArgumentError("Null trie_data in G2PVocabularyFb");
  }
  if (fb->offsets() == nullptr) {
    return absl::InvalidArgumentError("Null offsets in G2PVocabularyFb");
  }
  if (fb->encoded_romaji_data() == nullptr) {
    return absl::InvalidArgumentError(
        "Null encoded_romaji_data in G2PVocabularyFb");
  }
  ABSL_ASSIGN_OR_RETURN(auto list_offsets,
                        subako_nlp::hamlex::ListOffsets::From(fb->offsets()));
  subako_nlp::hamlex::Trie trie(fb->trie_data());
  return G2PVocabulary(std::move(trie), std::move(list_offsets), fb);
}

G2PVocabulary::EntriesRange G2PVocabulary::Lookup(
    absl::string_view span) const {
  return GetRomaji(trie_[span]);
}

G2PVocabulary::EntriesRange G2PVocabulary::GetRomaji(
    subako_nlp::hamlex::Trie::Id id) const {
  if (id == subako_nlp::hamlex::Trie::kInvalidId) {
    return EntriesRange({}, nullptr);
  }
  const subako_nlp::hamlex::ListOffsets::Span span = list_offsets_.Get(id);
  return EntriesRange(
      absl::string_view(reinterpret_cast<const char*>(
                            fb_->encoded_romaji_data()->data() + span.begin),
                        span.size),
      fb_);
}

}  // namespace mecari::foreign_to_kana
