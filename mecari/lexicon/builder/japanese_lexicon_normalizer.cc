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

#include "mecari/lexicon/builder/japanese_lexicon_normalizer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/btree_map.h"
#include "absl/container/btree_set.h"
#include "absl/functional/function_ref.h"
#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "mecari/corpus.pb.h"
#include "mecari/lexicon/japanese_dictionary_tag.h"
#include "mecari/proto_util.h"

namespace mecari {

namespace {

struct MergedTags {
  JapaneseDictionaryTagMaskType tags_mask = 0;

  void Extract(mecari::Token& token) {
    for (const int tag : token.tags()) {
      absl::StatusOr<JapaneseDictionaryTag> tag_enum =
          JapaneseDictionaryTagFromProto(tag);
      CHECK_OK(tag_enum);
      tags_mask |= static_cast<JapaneseDictionaryTagMaskType>(*tag_enum);
    }
    token.clear_tags();
  }

  void Merge(MergedTags& other) { tags_mask |= other.tags_mask; }

  void SetOnToken(mecari::Token& token) const {
    JapaneseDictionaryTagMaskType dup_tags;
    dup_tags = 0;
    auto mask = tags_mask;
    while (mask != 0) {
      const auto bit = mask & -mask;  // Get the rightmost set bit.
      mask -= bit;
      if ((dup_tags & bit) == 1) continue;
      dup_tags |= bit;
      token.add_tags(JapaneseDictionaryTagToProto(
          static_cast<JapaneseDictionaryTag>(bit)));
    }
  }
};

// Merges the Tokyo-type `lex_accent_type` and the Keihan-type
// `keihan_lex_accent` of each pron part.
struct MergedAccents {
  std::vector<std::vector<uint32_t>> parts_accents;
  // Keihan-type accents as `KeihanKey()`.
  std::vector<std::vector<uint64_t>> parts_keihan_keys;

  // Orders by type, then H before L. Keeps any type, so that the lexicon
  // builder can reject out-of-range ones.
  static uint64_t KeihanKey(const mecari::Token::PronPart::KeihanLexAccent& a) {
    return (uint64_t{a.type()} << 1) | (a.low_onset() ? 1 : 0);
  }

  void Extract(mecari::Token& token) {
    const size_t num_parts = token.pron_parts_size();
    parts_accents.resize(num_parts);
    parts_keihan_keys.resize(num_parts);
    for (int i = 0; i < num_parts; ++i) {
      mecari::Token::PronPart& pron_part = *token.mutable_pron_parts(i);
      parts_accents[i] = {pron_part.lex_accent_type().begin(),
                          pron_part.lex_accent_type().end()};
      pron_part.clear_lex_accent_type();
      parts_keihan_keys[i].clear();
      for (const auto& accent : pron_part.keihan_lex_accent()) {
        parts_keihan_keys[i].push_back(KeihanKey(accent));
      }
      pron_part.clear_keihan_lex_accent();
    }
  }

  void Merge(MergedAccents& other) {
    for (int i = 0; i < parts_accents.size(); ++i) {
      absl::c_move(other.parts_accents[i],
                   std::back_inserter(parts_accents[i]));
      absl::c_move(other.parts_keihan_keys[i],
                   std::back_inserter(parts_keihan_keys[i]));
    }
  }

  void SetOnToken(mecari::Token& token) {
    for (int i = 0; i < token.pron_parts_size(); ++i) {
      std::vector<uint32_t>& accents = parts_accents[i];
      absl::c_sort(accents);
      auto end = std::unique(accents.begin(), accents.end());
      token.mutable_pron_parts(i)->mutable_lex_accent_type()->Assign(
          accents.begin(), end);

      std::vector<uint64_t>& keys = parts_keihan_keys[i];
      absl::c_sort(keys);
      keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
      for (const uint64_t key : keys) {
        auto& accent = *token.mutable_pron_parts(i)->add_keihan_lex_accent();
        accent.set_type(static_cast<uint32_t>(key >> 1));
        accent.set_low_onset((key & 1) != 0);
      }
    }
  }
};

struct MergedKeep {
  bool keep = false;

  void Extract(mecari::Token& token) {
    keep = token.keep();
    token.clear_keep();
  }

  void Merge(MergedKeep& other) { keep |= other.keep; }

  void SetOnToken(mecari::Token& token) {
    if (keep) token.set_keep(true);
  }
};

struct MergedSummaries {
  std::vector<std::string> summaries;

  void Extract(mecari::Token& token) {
    if (token.summary().empty()) return;
    summaries.push_back(std::move(*token.mutable_summary()));
    token.clear_summary();
  }

  void Merge(MergedSummaries& other) {
    absl::c_move(other.summaries, std::back_inserter(summaries));
  }

  void SetOnToken(mecari::Token& token) {
    if (summaries.empty()) return;
    token.set_summary(absl::StrJoin(summaries, ", "));
  }
};

template <typename... Ts>
struct MergedAttributesT : Ts... {
  void Extract(mecari::Token& token) { (Ts::Extract(token), ...); }
  void Merge(MergedAttributesT& other) { (Ts::Merge(other), ...); }
  void SetOnToken(mecari::Token& token) { (Ts::SetOnToken(token), ...); }
};

using MergedAttributes =
    MergedAttributesT<MergedTags, MergedAccents, MergedKeep, MergedSummaries>;

bool HasNonStarPron(const mecari::Token& token) {
  return absl::c_any_of(token.pron_parts(),
                        [](const mecari::Token::PronPart& pron_part) {
                          return pron_part.pron() != "*";
                        });
}

// Merges tokens that are almost identical except for a few fields:
//
// 1. `lex_accent_types` and `keihan_lex_accent` are merged (deduplication
//    happens later)
// 2. `tags` are merged.
// 3. `summary` attributes are joined with ", ".
// 4. `keep` is set to true if any of the tokens has `keep() == true`.
std::vector<mecari::Token> MergeAttributes(
    const absl::btree_set<std::string>& serialized_tokens,
    std::vector<std::string>& skipped_star_pron_surfaces) {
  absl::btree_map<std::string, MergedAttributes> token_to_attributes;
  mecari::Token token;
  bool has_pron = false;

  for (const std::string& serialized_token : serialized_tokens) {
    CHECK(token.ParseFromString(serialized_token));
    MergedAttributes token_attributes;
    token_attributes.Extract(token);
    has_pron = has_pron || HasNonStarPron(token);
    if (auto [entry, inserted] = token_to_attributes.emplace(
            token.SerializeAsString(), token_attributes);
        !inserted) {
      entry->second.Merge(token_attributes);
    }
  }

  std::vector<mecari::Token> result;
  for (auto& [serialized_token, attributes] : token_to_attributes) {
    CHECK(token.ParseFromString(serialized_token));
    if (has_pron && !token.pron_parts().empty() && !HasNonStarPron(token)) {
      skipped_star_pron_surfaces.emplace_back(token.surface());
      continue;
    }
    attributes.SetOnToken(token);
    result.push_back(token);
  }

  return result;
}

void ClearStarPron(mecari::Token& token) {
  if (!token.pron_parts().empty() && !HasNonStarPron(token)) {
    token.clear_pron_parts();
  }
}

void ClearMecabInfo(mecari::Token& token) {
  token.clear_pos();
  token.clear_lid();
  token.clear_rid();
  token.clear_cost();
}

// Returns a map of surface => serialized tokens.
//
// Keys and values in this map are sorted.
// key: Token surface.
// value: A set of wire-format (serialized) `mecari.Token` protos.
absl::btree_map<std::string, absl::btree_set<std::string>> BuildMap(
    const mecari::TextDictionary& input, bool use_reading_instead_of_pron,
    bool remove_mecab_info) {
  absl::btree_map<std::string, absl::btree_set<std::string>> result;
  for (const mecari::Token& token : input.entries()) {
    mecari::Token token_copy = token;
    if (!token.reading_parts().empty()) {
      if (use_reading_instead_of_pron || token.pron_parts().empty()) {
        token_copy.clear_pron_parts();
        mecari::ExtractAndAppendElements(token_copy.mutable_reading_parts(),
                                         token_copy.mutable_pron_parts());
      } else {
        token_copy.clear_reading_parts();
      }
    }
    if (remove_mecab_info) ClearMecabInfo(token_copy);
    result[token.surface()].insert(token_copy.SerializeAsString());
  }
  return result;
}

}  // namespace

absl::StatusOr<mecari::TextDictionary> NormalizeJapaneseLexicon(
    const mecari::TextDictionary& input,
    const NormalizeJapaneseLexiconOptions& options) {
  mecari::TextDictionary result;
  const absl::btree_map<std::string, absl::btree_set<std::string>> map =
      BuildMap(input, options.use_reading_instead_of_pron,
               options.remove_mecab_info);

  std::vector<std::string> skipped_star_pron_surfaces;
  for (const auto& [surface, serialized_entries] : map) {
    if (!options.filter(surface)) continue;
    absl::c_move(
        MergeAttributes(serialized_entries, skipped_star_pron_surfaces),
        google::protobuf::RepeatedPtrFieldBackInserter(
            result.mutable_entries()));
  }

  for (mecari::Token& entry : *result.mutable_entries()) {
    ClearStarPron(entry);
  }

  if (!skipped_star_pron_surfaces.empty()) {
    LOG(WARNING)
        << "Assigning both * and valid pron to one surface is not allowed. "
        << "Skipped " << skipped_star_pron_surfaces.size()
        << " entries: " << absl::StrJoin(skipped_star_pron_surfaces, ", ");
  }

  return result;
}

}  // namespace mecari
