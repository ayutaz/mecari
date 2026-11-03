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

#include "mecari/lexicon/builder/japanese_lexicon_builder.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/btree_map.h"
#include "absl/container/flat_hash_map.h"
#include "absl/functional/function_ref.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "flatbuffers/vector.h"
#include "gloop/util/gtl/comparator.h"
#include "marisa/base.h"
#include "mecari/corpus.pb.h"
#include "mecari/lexicon/builder/compile_japanese_lexicon_stats.pb.h"
#include "mecari/lexicon/builder/field_encoders/japanese_mecab_context_info_encoder.h"
#include "mecari/lexicon/builder/japanese_lexicon_normalizer.h"
#include "mecari/lexicon/builder/japanese_pronunciation_list_data_builder.h"
#include "mecari/lexicon/japanese_dictionary_tag.h"
#include "mecari/lexicon/japanese_lexicon_data.h"
#include "mecari/lexicon/japanese_lexicon_data.lite.fbs.h"
#include "mecari/lexicon/japanese_pronunciation_list_data.lite.fbs.h"
#include "mecari/mecab_mozc/mecab_context_info.h"
#include "subako_nlp/hamlex/builder/encoders/varint32_encoder.h"
#include "subako_nlp/hamlex/builder/entry_list_trie_builder.h"
#include "subako_nlp/hamlex/builder/field_encoder.h"
#include "subako_nlp/hamlex/builder/trie_builder.h"
#include "subako_nlp/hamlex/entry_list_trie.lite.fbs.h"

namespace mecari {
namespace {

namespace hamlex = ::subako_nlp::hamlex;

constexpr double kKByte = 1024.0;
constexpr double kMByte = kKByte * kKByte;

template <typename T>
std::string DataSizeDebugString1fM(const flatbuffers::Vector<T>* data) {
  return absl::StrFormat("%.1fM", sizeof(T) * data->size() / kMByte);
}

template <typename T>
std::string DataSizeDebugString2fM(const flatbuffers::Vector<T>* data) {
  if (data == nullptr) return "0";
  return absl::StrFormat("%.2fM", sizeof(T) * data->size() / kMByte);
}

template <typename T>
std::string DataSizeDebugStringB(const flatbuffers::Vector<T>* data) {
  return absl::StrFormat("%dB", sizeof(T) * data->size());
}

std::string DataSizeDebugString(const JapanesePronunciationListDataFb* data) {
  if (data == nullptr) return "0";
  return absl::StrCat(
      "trie=", DataSizeDebugString1fM(data->trie()), " spelling_to_trie_index=",
      DataSizeDebugString1fM(data->spelling_to_trie_index()->array()));
}

std::string DataSizeDebugString(const hamlex::EntryListTrieFb* data) {
  return absl::StrCat(
      "trie=", DataSizeDebugString1fM(data->trie_data()),
      " entries=", DataSizeDebugString2fM(data->entry_list_data()),
      " entry_offsets=", DataSizeDebugString2fM(data->entry_list_offsets()));
}

std::string DataSizeDebugString(const HamlexJapaneseLexiconDataFb* data) {
  return absl::StrCat("entry_list_trie=(",
                      DataSizeDebugString(data->entry_list_trie()),
                      ") pronunciation_data=(",
                      DataSizeDebugString(data->pronunciation_data()), ")");
}

using JapaneseDictionaryTagMaskEncoder =
    hamlex::EncoderTypeAlias<hamlex::Varint32Encoder,
                             HamlexJapaneseLexiconData::TagsMask>;

using JapaneseLexiconFieldsEncoder = hamlex::FieldsEncoder<
    hamlex::FieldEncoder<HamlexJapaneseLexiconData::kTagMaskId,
                         JapaneseDictionaryTagMaskEncoder>,
    hamlex::FieldEncoder<HamlexJapaneseLexiconData::kMecabContextInfoId,
                         JapaneseMecabContextInfoEncoder>>;

class SpellingsData {
 public:
  static SpellingsData Build(const mecari::TextDictionary& proto);

  const hamlex::TrieBuilderResult& trie_builder_result() const {
    return trie_builder_result_;
  }

  std::size_t size() const { return spelling_to_index_.size(); }

 private:
  static std::vector<absl::string_view> GetSpellings(
      const mecari::TextDictionary& proto);

  SpellingsData(
      absl::flat_hash_map<absl::string_view, std::size_t>&& spelling_to_index,
      hamlex::TrieBuilderResult&& trie_builder_result)
      : spelling_to_index_(std::move(spelling_to_index)),
        trie_builder_result_(std::move(trie_builder_result)) {}

  absl::flat_hash_map<absl::string_view, std::size_t> spelling_to_index_;
  hamlex::TrieBuilderResult trie_builder_result_;
};

std::vector<absl::string_view> SpellingsData::GetSpellings(
    const mecari::TextDictionary& proto) {
  std::vector<absl::string_view> result;
  for (const mecari::Token& entry : proto.entries())
    result.push_back(entry.surface());
  absl::c_sort(result);
  result.erase(std::unique(result.begin(), result.end()), result.end());
  return result;
}

SpellingsData SpellingsData::Build(const mecari::TextDictionary& proto) {
  const std::vector<absl::string_view> spellings = GetSpellings(proto);
  absl::flat_hash_map<absl::string_view, size_t> spelling_to_index;
  std::size_t i = 0;
  for (const absl::string_view spelling : spellings)
    spelling_to_index[spelling] = i++;

  const int spellings_trie_options =
      MARISA_LABEL_ORDER | MARISA_TINY_CACHE | MARISA_BINARY_TAIL;
  return SpellingsData{
      std::move(spelling_to_index),
      hamlex::TrieBuilder::BuildWithSmallestsOptions(
          spellings, {spellings_trie_options | 3, spellings_trie_options | 4})};
}

std::vector<std::pair<absl::string_view, std::vector<const mecari::Token*>>>
GroupBySpelling(const mecari::TextDictionary& proto) {
  absl::flat_hash_map<absl::string_view, std::vector<const mecari::Token*>> map;
  for (const mecari::Token& entry : proto.entries()) {
    if (entry.surface().empty()) continue;
    map[entry.surface()].push_back(&entry);
  }
  std::vector<std::pair<absl::string_view, std::vector<const mecari::Token*>>>
      result(map.begin(), map.end());
  absl::c_sort(result, gtl::OrderByFirst());
  return result;
}

// `spellings_trie` must not be null and must outlive the result.
absl::StatusOr<JapanesePronunciationListDataBuilderResult>
BuildPronunciationData(
    const hamlex::TrieBuilderResult& spellings_trie,
    absl::Span<
        const std::pair<absl::string_view, std::vector<const mecari::Token*>>>
        entries_per_spelling) {
  JapanesePronunciationListDataBuilder builder{&spellings_trie};
  for (const auto& [_, entries] : entries_per_spelling) builder.Add(entries);
  return std::move(builder).Build();
}

class JapaneseLexiconBuilder {
  // Explicit type aliases for readability (otherwise we'd have to use `auto`).
  using EntryListTrieBuilder = decltype(hamlex::EntryListTrieBuilder(
      std::declval<hamlex::TrieBuilderResult*>(),
      std::declval<JapaneseLexiconFieldsEncoder>()));
  using EntryListEncoder = decltype(std::declval<EntryListTrieBuilder>().Add());
  using EntryEncoder = decltype(std::declval<EntryListEncoder>().AddEntry());

 public:
  JapaneseLexiconBuilder(flatbuffers::FlatBufferBuilder& fbb,
                         const mecari::TextDictionary& text_dictionary,
                         bool populate_mecab_context_info,
                         CompileJapaneseLexiconStats* stats)
      : fbb_(fbb),
        text_dictionary_(text_dictionary),
        populate_mecab_context_info_(populate_mecab_context_info),
        stats_(stats) {}
  absl::StatusOr<flatbuffers::Offset<HamlexJapaneseLexiconDataFb>> Build() &&;

 private:
  flatbuffers::FlatBufferBuilder& fbb_;
  const mecari::TextDictionary& text_dictionary_;
  const bool populate_mecab_context_info_;
  CompileJapaneseLexiconStats* stats_;
};

absl::StatusOr<flatbuffers::Offset<HamlexJapaneseLexiconDataFb>>
JapaneseLexiconBuilder::Build() && {
  const SpellingsData spellings_data = SpellingsData::Build(text_dictionary_);
  if (stats_ != nullptr) {
    stats_->set_spellings(spellings_data.size());
  }

  const std::vector<
      std::pair<absl::string_view, std::vector<const mecari::Token*>>>
      entries_per_spelling = GroupBySpelling(text_dictionary_);

  hamlex::EntryListTrieBuilder entry_list_trie_builder{
      &spellings_data.trie_builder_result(),
      JapaneseLexiconFieldsEncoder{JapaneseDictionaryTagMaskEncoder{},
                                   JapaneseMecabContextInfoEncoder{}}};
  absl::btree_map<mecari::Token::DictionaryTag, std::size_t>
      stats_entries_per_tag;
  for (std::size_t spelling_index = 0;
       spelling_index < entries_per_spelling.size(); ++spelling_index) {
    const auto& [spelling, entries] = entries_per_spelling[spelling_index];
    if (stats_ != nullptr)
      stats_->set_entries(stats_->entries() + entries.size());

    EntryListEncoder entry_list_builder = entry_list_trie_builder.Add();
    for (const mecari::Token* entry : entries) {
      EntryEncoder entry_builder = entry_list_builder.AddEntry();
      if (!entry->tags().empty()) {
        mecari::JapaneseDictionaryTagMaskType tags_mask = 0;
        for (const int tag : entry->tags()) {
          ABSL_ASSIGN_OR_RETURN(const mecari::JapaneseDictionaryTag dict_tag,
                                mecari::JapaneseDictionaryTagFromProto(tag));
          tags_mask |= static_cast<decltype(tags_mask)>(dict_tag);
          ++stats_entries_per_tag[static_cast<mecari::Token::DictionaryTag>(
              tag)];
        }
        ABSL_RETURN_IF_ERROR(entry_builder.Encode(
            HamlexJapaneseLexiconData::TagsMask{tags_mask}));
      }
      if (populate_mecab_context_info_ &&
          (entry->cost() != 0 || entry->lid() != 0 || entry->rid() != 0)) {
        ABSL_RETURN_IF_ERROR(
            entry_builder.Encode(mecari::DictionaryMecabContextInfo{
                static_cast<int16_t>(entry->cost()), entry->lid(),
                entry->rid()}));
      }
    }
    if (stats_ != nullptr && entry_list_builder.IsSingleEmptyEntry()) {
      stats_->set_empty_entry_lists(stats_->empty_entry_lists() + 1);
    }
  }

  if (stats_ != nullptr) {
    stats_->mutable_entries_per_tag()->Reserve(stats_entries_per_tag.size());
    for (const auto [tag, count] : stats_entries_per_tag) {
      CompileJapaneseLexiconStats::TagStats& tag_stats =
          *stats_->add_entries_per_tag();
      tag_stats.set_tag(tag);
      tag_stats.set_count(count);
    }
  }

  std::size_t duplicate_entry_lists;
  const flatbuffers::Offset<hamlex::EntryListTrieFb> entry_list_trie_fb =
      std::move(entry_list_trie_builder)
          .Build(stats_ != nullptr ? &duplicate_entry_lists : nullptr)
          .ToFlatBuffer(fbb_);
  if (stats_ != nullptr) {
    stats_->set_duplicate_entry_lists(duplicate_entry_lists);
  }

  flatbuffers::Offset<JapanesePronunciationListDataFb> pronunciation_data_fb;
  if (!entries_per_spelling.empty()) {
    ABSL_ASSIGN_OR_RETURN(
        const JapanesePronunciationListDataBuilderResult pronunciation_data,
        BuildPronunciationData(spellings_data.trie_builder_result(),
                               entries_per_spelling));
    if (stats_ != nullptr) {
      stats_->set_unique_pronunciation_lists(pronunciation_data.unique_size());
    }

    ABSL_ASSIGN_OR_RETURN(pronunciation_data_fb,
                          pronunciation_data.ToFlatBuffer(fbb_));
  }

  const flatbuffers::Offset<HamlexJapaneseLexiconDataFb> result =
      CreateHamlexJapaneseLexiconDataFb(fbb_, entry_list_trie_fb,
                                        pronunciation_data_fb);
  if (stats_ != nullptr) {
    stats_->set_data_size_debug_string(
        DataSizeDebugString(flatbuffers::GetTemporaryPointer(fbb_, result)));
  }
  return result;
}

}  // namespace

absl::StatusOr<flatbuffers::Offset<HamlexJapaneseLexiconDataFb>>
CompileJapaneseLexicon(
    flatbuffers::FlatBufferBuilder& fbb,
    const mecari::TextDictionary& text_dictionary,
    bool use_reading_instead_of_pron, bool populate_mecab_context_info,
    absl::FunctionRef<bool(absl::string_view surface)> filter,
    CompileJapaneseLexiconStats* stats) {
  ABSL_ASSIGN_OR_RETURN(
      const mecari::TextDictionary normalized_text_dictionary,
      NormalizeJapaneseLexicon(
          text_dictionary,
          NormalizeJapaneseLexiconOptions{
              .use_reading_instead_of_pron = use_reading_instead_of_pron,
              .remove_mecab_info = !populate_mecab_context_info,
              .filter = filter,
          }));
  return JapaneseLexiconBuilder(fbb, normalized_text_dictionary,
                                populate_mecab_context_info, stats)
      .Build();
}

}  // namespace mecari
