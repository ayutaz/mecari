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

#include "mecari/lexicon/builder/japanese_pronunciation_list_data_builder.h"

#include <utility>
#include <vector>

#include "absl/status/status_matchers.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/lexicon/japanese_pronunciation_list_data.h"
#include "mecari/lexicon/japanese_pronunciation_list_data.lite.fbs.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "subako_nlp/hamlex/builder/trie_builder.h"

namespace mecari {
namespace {

TEST(JapanesePronunciationListDataBuilderTest, Basic) {
  subako_nlp::hamlex::TrieBuilder trie_builder;
  trie_builder.Add("日");
  trie_builder.Add("R・マドリード");
  const subako_nlp::hamlex::TrieBuilderResult trie_builder_result =
      std::move(trie_builder).Build();

  JapanesePronunciationListDataBuilder builder{&trie_builder_result};
  std::vector<mecari::Token> entries;

  {
    mecari::Token& hi = entries.emplace_back();
    hi.set_surface("日");
    hi.add_pron_parts()->set_pron("ひ");
  }
  {
    mecari::Token& nichi = entries.emplace_back();
    nichi.set_surface("日");
    nichi.add_pron_parts()->set_pron("にち");
  }
  {
    mecari::Token& real_madrid = entries.emplace_back();
    real_madrid.set_surface("R・マドリード");
    real_madrid.add_pron_parts()->set_pron("れある");
    real_madrid.add_pron_parts()->set_pron("まどりーど");
  }

  builder.Add({&entries[0], &entries[1]});
  builder.Add({&entries[2]});

  ABSL_ASSERT_OK_AND_ASSIGN(
      const JapanesePronunciationListDataBuilderResult result,
      std::move(builder).Build());
  EXPECT_EQ(result.unique_size(), 2);

  flatbuffers::FlatBufferBuilder fbb;
  ABSL_ASSERT_OK_AND_ASSIGN(
      const flatbuffers::Offset<JapanesePronunciationListDataFb> fb_offset,
      result.ToFlatBuffer(fbb));

  ABSL_ASSERT_OK_AND_ASSIGN(
      const JapanesePronunciationListData pronunciations,
      JapanesePronunciationListData::From(
          flatbuffers::GetTemporaryPointer(fbb, fb_offset)));

  {
    const JapanesePronunciationListData::PronunciationsIteratorRange results =
        pronunciations[trie_builder_result.id(0)];
    EXPECT_FALSE(results.empty());
    EXPECT_EQ(results.size(), 2);
    JapanesePronunciationListData::PronunciationsIterator prons_iterator =
        results.begin();
    {
      const JapanesePronunciationListData::PronunciationPartsIteratorRange
          parts = *prons_iterator;
      EXPECT_FALSE(parts.empty());
      EXPECT_EQ(parts.size(), 1);
      JapanesePronunciationListData::PronunciationPartsIterator parts_iterator =
          parts.begin();
      EXPECT_EQ((*parts_iterator).pron, "ひ");
      ++parts_iterator;
      EXPECT_EQ(parts_iterator, parts.end());
    }
    ++prons_iterator;
    {
      const JapanesePronunciationListData::PronunciationPartsIteratorRange
          parts = *prons_iterator;
      EXPECT_FALSE(parts.empty());
      EXPECT_EQ(parts.size(), 1);
      JapanesePronunciationListData::PronunciationPartsIterator parts_iterator =
          parts.begin();
      EXPECT_EQ((*parts_iterator).pron, "にち");
      ++parts_iterator;
      EXPECT_EQ(parts_iterator, parts.end());
    }
    ++prons_iterator;
    EXPECT_EQ(prons_iterator, results.end());
  }

  {
    const JapanesePronunciationListData::PronunciationsIteratorRange results =
        pronunciations[trie_builder_result.id(1)];
    EXPECT_FALSE(results.empty());
    EXPECT_EQ(results.size(), 1);
    JapanesePronunciationListData::PronunciationsIterator prons_iterator =
        results.begin();
    {
      const JapanesePronunciationListData::PronunciationPartsIteratorRange
          parts = *prons_iterator;
      EXPECT_FALSE(parts.empty());
      EXPECT_EQ(parts.size(), 2);
      JapanesePronunciationListData::PronunciationPartsIterator parts_iterator =
          parts.begin();
      EXPECT_EQ((*parts_iterator).pron, "れある");
      ++parts_iterator;
      EXPECT_EQ((*parts_iterator).pron, "まどりーど");
      ++parts_iterator;
      EXPECT_EQ(parts_iterator, parts.end());
    }
    ++prons_iterator;
    EXPECT_EQ(prons_iterator, results.end());
  }
}

}  // namespace
}  // namespace mecari
