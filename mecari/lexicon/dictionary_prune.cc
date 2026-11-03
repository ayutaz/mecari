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

#include "mecari/lexicon/dictionary_prune.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/btree_map.h"
#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"
#include "mecari/corpus_to_ltsv.h"
#include "mecari/japanese_lattice_populator.h"
#include "mecari/proto_util.h"
#include "mecari/special_prons.h"
#include "mecari/text.h"
#include "mecari/util.h"
#include "re2/re2.h"
#include "subako_nlp/unicode/utf8_decode.h"
#include "subako_nlp/unicode/utf8_fold_case.h"

namespace mecari {

namespace {

using ::subako_nlp::UnsafeFirstUtf8CodePointSlice;

std::string JoinPronsWithSpace(const Token& token) {
  return absl::StrJoin(token.pron_parts(), " ",
                       [](std::string* out, const Token::PronPart& pron_part) {
                         absl::StrAppend(out, pron_part.pron());
                       });
}

bool AllSamePron(const std::vector<Token*>& tokens) {
  const auto* first = tokens[0];
  for (std::size_t i = 1; i < tokens.size(); ++i) {
    const auto* token = tokens[i];
    if (token->pron_parts_size() != first->pron_parts_size()) return false;
    for (std::size_t j = 0; j < first->pron_parts_size(); ++j)
      if (token->pron_parts(j).pron() != first->pron_parts(j).pron())
        return false;
  }
  return true;
}

void AddTags(const google::protobuf::RepeatedField<int>& tags,
             absl::flat_hash_set<Token::DictionaryTag>& out) {
  for (const auto tag : tags)
    out.insert(static_cast<Token::DictionaryTag>(tag));
}

void SetTags(const absl::flat_hash_set<Token::DictionaryTag>& tags,
             google::protobuf::RepeatedField<int>* out) {
  std::vector<Token::DictionaryTag> sorted_tags(tags.begin(), tags.end());
  absl::c_sort(sorted_tags);
  out->Clear();
  out->Reserve(sorted_tags.size());
  for (auto& tag : sorted_tags) out->Add(tag);
}

void MergeSamePronTokens(absl::string_view folded_surface,
                         std::vector<Token*>& tokens,
                         absl::flat_hash_set<Token*>& to_remove,
                         TextDictionary* text_dictionary) {
  absl::flat_hash_map<std::string, std::vector<std::size_t>>
      surface_to_keep_indices;
  for (std::size_t i = 0; i < tokens.size(); ++i) {
    if (tokens[i]->keep()) {
      surface_to_keep_indices[tokens[i]->surface()].push_back(i);
    }
  }
  const auto merge_with_filter = [&](Token& out, auto filter_fn) {
    absl::flat_hash_set<Token::DictionaryTag> tags;
    AddTags(out.tags(), tags);
    for (std::size_t i = 0; i < tokens.size(); ++i) {
      if (!filter_fn(*tokens[i])) continue;
      AddTags(tokens[i]->tags(), tags);
      to_remove.insert(tokens[i]);
    }
    SetTags(tags, out.mutable_tags());
  };

  if (surface_to_keep_indices.empty() ||
      (surface_to_keep_indices.size() == 1 &&
       surface_to_keep_indices.begin()->first == folded_surface)) {
    // Simple case: Merge everything into a single token.
    std::size_t keep_index = surface_to_keep_indices.empty()
                                 ? 0
                                 : surface_to_keep_indices.begin()->second[0];
    auto& keep_token = *tokens[keep_index];
    keep_token.set_surface(folded_surface);
    merge_with_filter(keep_token, [&keep_token](const Token& token) -> bool {
      return &token != &keep_token;
    });
  } else {
    // Multiple `keep` tokens with different surfaces: Merge per-surface.
    for (auto& [keep_surface, keep_indices] : surface_to_keep_indices) {
      auto& keep_token = *tokens[keep_indices[0]];
      merge_with_filter(keep_token, [&keep_token](const Token& token) -> bool {
        return &token != &keep_token && token.surface() == keep_token.surface();
      });
    }

    // If there was no folded `keep` surface, create one.
    if (!surface_to_keep_indices.contains(folded_surface)) {
      Token& case_folded = *text_dictionary->add_entries();
      case_folded = *tokens[surface_to_keep_indices.begin()->second[0]];
      case_folded.clear_keep();
      case_folded.set_surface(folded_surface);
      absl::flat_hash_set<Token::DictionaryTag> tags;
      for (std::size_t i = 0; i < tokens.size(); ++i) {
        AddTags(tokens[i]->tags(), tags);
        if (!tokens[i]->keep()) to_remove.insert(tokens[i]);
      }
      SetTags(tags, case_folded.mutable_tags());
    }
  }
}

}  // namespace

absl::Status CaseFoldDictionary(TextDictionary* text_dictionary) {
  absl::btree_map<std::string, std::vector<Token*>> dic;
  for (auto& token : *(text_dictionary->mutable_entries())) {
    if (!mecari_util::IsCaseSensitive(token.surface())) continue;
    std::string folded;
    ABSL_RETURN_IF_ERROR(subako_nlp::Utf8FoldCase(token.surface(), folded));
    dic[std::move(folded)].emplace_back(&token);
  }

  Text text;
  const auto is_single_unknown_node = [&](absl::string_view surface) {
    CHECK_OK(text.Set(surface));
    return surface.size() == FindOovSpan(text).size();
  };

  const auto has_lower_upper = [](absl::string_view surface) {
    static LazyRE2 kMixedCase = {R"(\p{Ll}\p{Lu})"};
    return RE2::PartialMatch(surface, *kMixedCase);
  };

  const auto is_capitalized = [](const Token* token, absl::string_view folded) {
    const absl::string_view folded_0 = UnsafeFirstUtf8CodePointSlice(folded);
    const absl::string_view surface = token->surface();
    // case-folded == decapitalized?
    const absl::string_view surface_0 = UnsafeFirstUtf8CodePointSlice(surface);
    std::string folded_surface_0;
    if (!subako_nlp::Utf8FoldCase(surface_0, folded_surface_0).ok()) {
      return false;
    }
    return folded_0 == folded_surface_0 &&
           folded.substr(folded_0.size()) == surface.substr(surface_0.size());
  };

  absl::flat_hash_set<Token*> to_remove;
  std::size_t num_added = 0;
  for (auto& [folded, tokens] : dic) {
    absl::flat_hash_set<absl::string_view> surfaces;
    surfaces.reserve(tokens.size());
    for (const auto* token : tokens) surfaces.emplace(token->surface());

    // All the surfaces have the same pron?
    // Merge the tokens if all the surfaces would be processed as a single
    // unknown node.
    const bool all_same_pron = AllSamePron(tokens);
    if (all_same_pron && absl::c_all_of(surfaces, is_single_unknown_node)) {
      MergeSamePronTokens(folded, tokens, to_remove, text_dictionary);
      continue;
    }

    // Add case-folded if not present (derived from capitalized).
    if (surfaces.contains(folded)) continue;

    // If tokens that have code points from different scripts, it may be
    // dangerous to case-fold them, e.g. "kΩ" is kilo-ohms but "kω" is not.
    if (mecari_util::IsMultipleScripts(folded)) continue;

    // All same pron, no case-folded version present, and isn't a single unknown
    // node. Add case-folded version.
    if (all_same_pron) {
      const Token* safe_to_fold = nullptr;
      for (const auto* token : tokens) {
        // Tokens such as "mA" are not safe to fold.
        // E.g. "mA" is milli-amperes but "ma" is not.
        if (has_lower_upper(token->surface())) continue;
        safe_to_fold = token;
        break;
      }
      if (safe_to_fold != nullptr) {
        Token* case_folded = text_dictionary->add_entries();
        ++num_added;
        *case_folded = *safe_to_fold;
        case_folded->set_surface(folded);
        continue;
      }
    }

    for (const auto* token : tokens) {
      // Add a case-folded entry from each capitalized entry.
      if (!is_capitalized(token, folded)) continue;
      Token* case_folded = text_dictionary->add_entries();
      ++num_added;
      *case_folded = *token;
      case_folded->set_surface(folded);
    }
  }

  std::vector<std::size_t> indices_to_remove;
  std::size_t index = 0;
  for (auto& token : *text_dictionary->mutable_entries()) {
    if (to_remove.contains(&token)) indices_to_remove.push_back(index);
    ++index;
  }
  mecari::RemoveAt(text_dictionary->mutable_entries(), indices_to_remove);

  LOG(INFO) << "CaseFoldDictionary: Added " << num_added << ", removed "
            << indices_to_remove.size();

  return absl::OkStatus();
}  // namespace mecari

absl::Status RemoveUnnecessaryVocab(const TrainingCorpus& training_corpus,
                                    TextDictionary* text_dictionary) {
  absl::flat_hash_map<std::string, absl::flat_hash_set<std::string>>
      corpus_surface_prons;
  for (const auto& sentence : training_corpus.sentences()) {
    for (const auto& token : sentence.tokens()) {
      if (IsUnkToken(token)) continue;
      std::string folded_surface;
      ABSL_RETURN_IF_ERROR(
          subako_nlp::Utf8FoldCase(token.surface(), folded_surface));
      corpus_surface_prons[std::move(folded_surface)].insert(
          JoinPronsWithSpace(token));
    }
  }

  TextDictionary output;
  for (const auto& token : text_dictionary->entries()) {
    // Never remove sil and empty prons.
    // These prons may be part of COMPOUND sil tokens in the corpus.
    //
    // Rather than trying to detect them, we simply never remove them,
    // because all the sil and empty entries we have have been added manually
    // anyway.
    if (token.keep() ||
        (token.pron_parts_size() == 1 &&
         (absl::StartsWith(token.pron_parts(0).pron(), kAnySil) ||
          token.pron_parts(0).pron() == kEmptyPron))) {
      *(output.add_entries()) = token;
      continue;
    }

    std::string folded_surface;
    ABSL_RETURN_IF_ERROR(
        subako_nlp::Utf8FoldCase(token.surface(), folded_surface));
    const auto it = corpus_surface_prons.find(folded_surface);
    if (it != corpus_surface_prons.end()) {
      // Seen in the corpus but never with this pron.
      const auto& corpus_prons = it->second;
      if (!corpus_prons.empty()) {
        const std::string pron = JoinPronsWithSpace(token);
        if (!corpus_prons.contains(pron)) {
          ABSL_ASSIGN_OR_RETURN(std::string ltsv,
                                ToLTSV(token, kLTSVDictionaryFlags));
          VLOG(1) << "Removing unnecessary vocab: " << ltsv;
          continue;
        }
      }
    }
    *(output.add_entries()) = token;
  }

  const std::size_t num_removed =
      text_dictionary->entries_size() - output.entries_size();
  if (num_removed > 0) {
    LOG(INFO) << "Removed " << num_removed
              << " prons from the dictionary that were never seen in the "
                 "training data for surfaces seen in training data with other "
                 "non-* prons";
  }

  *text_dictionary = std::move(output);

  return absl::OkStatus();
}

}  // namespace mecari
