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

#include "mecari/lexicon/builder/japanese_dictionary_builder.h"

#include <cstdint>
#include <initializer_list>
#include <optional>

#include "absl/status/status_matchers.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/keihan_lexical_accent.h"
#include "mecari/lexicon/japanese_dictionary_tag.h"
#include "mecari/lexicon/japanese_lexicon.h"
#include "mecari/lexicon/japanese_lexicon_data.lite.fbs.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::testing::ElementsAre;
using ::testing::Eq;
using ::testing::FieldsAre;
using ::testing::Optional;

JapaneseDictionaryTagMaskType Tags(
    std::initializer_list<JapaneseDictionaryTag> tags) {
  return JapaneseDictionaryTagsMask(tags);
}

TEST(JapaneseDictionaryTest, Basic) {
  TextDictionary text_dictionary;

  auto* entry1 = text_dictionary.add_entries();
  entry1->set_surface("a");
  {
    auto& pron_part = *entry1->add_pron_parts();
    pron_part.set_pron("あー");
    pron_part.add_lex_accent_type(1);
    pron_part.add_lex_accent_type(2);
    pron_part.add_lex_accent_type(3);
  }
  entry1->set_cost(-100);
  entry1->set_lid(10);
  entry1->set_rid(20);

  auto* entry2 = text_dictionary.add_entries();
  entry2->set_surface("b");
  {
    auto& pron_part = *entry2->add_pron_parts();
    pron_part.set_pron("びー");
    pron_part.set_spelling("B");
    pron_part.add_lex_accent_type(0);
  }
  entry2->set_cost(1024);

  auto* entry3 = text_dictionary.add_entries();
  entry3->set_surface("c");
  entry3->add_pron_parts()->set_pron("しー");
  entry3->set_cost(-1024);
  entry3->set_lid(100000);
  entry3->set_rid(200000);

  flatbuffers::FlatBufferBuilder fbb;
  ABSL_ASSERT_OK_AND_ASSIGN(auto data_offset, JapaneseDictionaryBuilder::Build(
                                                  text_dictionary, &fbb, true));
  fbb.Finish(data_offset);
  const auto* data =
      flatbuffers::GetRoot<HamlexJapaneseLexiconDataFb>(fbb.GetBufferPointer());

  ABSL_ASSERT_OK_AND_ASSIGN(const HamlexJapaneseLexicon dic,
                            HamlexJapaneseLexicon::From(data));

  EXPECT_THAT(
      dic.PrefixSearch("a"),
      ElementsAre(FieldsAre(
          "a", ElementsAre(FieldsAre(
                   ElementsAre(FieldsAre("あー", ElementsAre(1, 2, 3), "")),
                   Tags({}), Optional(FieldsAre(65436, 10, 20)))))));

  EXPECT_THAT(dic.PrefixSearch("b"),
              ElementsAre(FieldsAre(
                  "b", ElementsAre(FieldsAre(
                           ElementsAre(FieldsAre("びー", ElementsAre(0), "B")),
                           Tags({}), Optional(FieldsAre(1024, 0, 0)))))));
}

// Keihan-type lexical accents go through the compiled lexicon after the
// Tokyo-type ones, as `kKeihanLexicalAccentLexiconOffset + code`.
TEST(JapaneseDictionaryTest, KeihanLexAccents) {
  TextDictionary text_dictionary;
  {
    auto* entry = text_dictionary.add_entries();
    entry->set_surface("雨");
    auto& pron_part = *entry->add_pron_parts();
    pron_part.set_pron("あめ");
    pron_part.add_lex_accent_type(1);
    auto& keihan = *pron_part.add_keihan_lex_accent();
    keihan.set_low_onset(true);
    keihan.set_type(2);
  }
  {
    // Rows of the same word with other values are merged.
    auto* entry = text_dictionary.add_entries();
    entry->set_surface("雨");
    auto& pron_part = *entry->add_pron_parts();
    pron_part.set_pron("あめ");
    pron_part.add_lex_accent_type(1);
    pron_part.add_keihan_lex_accent()->set_type(1);
  }
  {
    // Keihan-type only (no Tokyo-type aType).
    auto* entry = text_dictionary.add_entries();
    entry->set_surface("飴");
    auto& pron_part = *entry->add_pron_parts();
    pron_part.set_pron("あめ");
    pron_part.add_keihan_lex_accent()->set_type(0);
  }
  {
    // Tokyo-type only.
    auto* entry = text_dictionary.add_entries();
    entry->set_surface("橋");
    auto& pron_part = *entry->add_pron_parts();
    pron_part.set_pron("はし");
    pron_part.add_lex_accent_type(2);
  }

  flatbuffers::FlatBufferBuilder fbb;
  ABSL_ASSERT_OK_AND_ASSIGN(
      auto data_offset,
      JapaneseDictionaryBuilder::Build(text_dictionary, &fbb, false));
  fbb.Finish(data_offset);
  const auto* data =
      flatbuffers::GetRoot<HamlexJapaneseLexiconDataFb>(fbb.GetBufferPointer());
  ABSL_ASSERT_OK_AND_ASSIGN(const HamlexJapaneseLexicon dic,
                            HamlexJapaneseLexicon::From(data));

  constexpr uint32_t kOffset = kKeihanLexicalAccentLexiconOffset;
  constexpr uint32_t kH0 = kOffset + 0, kH1 = kOffset + 1,
                     kL2 = kOffset + 0x20 + 2;
  EXPECT_THAT(
      dic.PrefixSearch("雨"),
      ElementsAre(FieldsAre(
          "雨",
          ElementsAre(FieldsAre(
              ElementsAre(FieldsAre("あめ", ElementsAre(1, kH1, kL2), "")),
              Tags({}), Eq(std::nullopt))))));
  EXPECT_THAT(
      dic.PrefixSearch("飴"),
      ElementsAre(FieldsAre(
          "飴", ElementsAre(FieldsAre(
                    ElementsAre(FieldsAre("あめ", ElementsAre(kH0), "")),
                    Tags({}), Eq(std::nullopt))))));
  EXPECT_THAT(dic.PrefixSearch("橋"),
              ElementsAre(FieldsAre(
                  "橋", ElementsAre(FieldsAre(
                            ElementsAre(FieldsAre("はし", ElementsAre(2), "")),
                            Tags({}), Eq(std::nullopt))))));
}

// Types beyond the lexicon encoding are rejected instead of being misread.
TEST(JapaneseDictionaryTest, KeihanLexAccentOutOfRange) {
  TextDictionary text_dictionary;
  auto* entry = text_dictionary.add_entries();
  entry->set_surface("x");
  auto& pron_part = *entry->add_pron_parts();
  pron_part.set_pron("えっくす");
  pron_part.add_keihan_lex_accent()->set_type(32);
  flatbuffers::FlatBufferBuilder fbb;
  EXPECT_FALSE(
      JapaneseDictionaryBuilder::Build(text_dictionary, &fbb, false).ok());
}

// A Tokyo-type type that would be read as a Keihan-type accent is rejected.
TEST(JapaneseDictionaryTest, TokyoLexAccentBelowKeihanOffset) {
  TextDictionary text_dictionary;
  auto* entry = text_dictionary.add_entries();
  entry->set_surface("x");
  auto& pron_part = *entry->add_pron_parts();
  pron_part.set_pron("えっくす");
  pron_part.add_lex_accent_type(kKeihanLexicalAccentLexiconOffset);
  flatbuffers::FlatBufferBuilder fbb;
  EXPECT_FALSE(
      JapaneseDictionaryBuilder::Build(text_dictionary, &fbb, false).ok());
}

}  // namespace
}  // namespace mecari
