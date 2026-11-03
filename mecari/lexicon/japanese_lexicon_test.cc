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

#include "mecari/lexicon/japanese_lexicon.h"

#include <initializer_list>
#include <memory>
#include <optional>
#include <sstream>
#include <string>

#include "absl/log/check.h"
#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/filesystem.h"
#include "mecari/lexicon/builder/japanese_lexicon_builder.h"
#include "mecari/lexicon/japanese_dictionary_tag.h"
#include "mecari/lexicon/japanese_lexicon_data.lite.fbs.h"
#include "mecari/testing/get_runfiles_dir.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::testing::ElementsAre;
using ::testing::Eq;
using ::testing::FieldsAre;
using ::testing::IsEmpty;
using ::testing::Optional;

mecari::TextDictionary GetBasicDictionary() {
  mecari::TextDictionary dict;
  CHECK_OK(
      filesystem::GetTextProto(::mecari::testing::GetDataDependencyFilepath(
                                   "mecari/mecari/lexicon/testdata/"
                                   "basic_dictionary.textproto"),
                               &dict));
  return dict;
}

JapaneseDictionaryTagMaskType Tags(
    std::initializer_list<JapaneseDictionaryTag> tags) {
  return JapaneseDictionaryTagsMask(tags);
}

TEST(HamlexJapaneseLexiconTest, Basic) {
  ABSL_ASSERT_OK_AND_ASSIGN(const HamlexJapaneseLexicon lexicon,
                            BuildHamlexJapaneseLexicon(GetBasicDictionary()));
  EXPECT_THAT(lexicon["not-in-the-lexicon"], IsEmpty());
  // `ElementsAre` to test iteration over an empty result:
  EXPECT_THAT(lexicon["not-in-the-lexicon"], ElementsAre());

  EXPECT_THAT(lexicon["有鱗"],
              ElementsAre(FieldsAre(
                  ElementsAre(FieldsAre("ゆーりん", ElementsAre(3), "")),
                  Tags({}), Eq(std::nullopt))));
  EXPECT_THAT(lexicon["!"],
              ElementsAre(FieldsAre(
                  ElementsAre(FieldsAre("かんたんふ", ElementsAre(), "")),
                  Tags({JapaneseDictionaryTag::VERBATIM,
                        JapaneseDictionaryTag::EMOJI_CONCISE}),
                  Eq(std::nullopt))));

  EXPECT_THAT(lexicon["NHK"],
              ElementsAre(FieldsAre(
                  ElementsAre(FieldsAre("えぬえちけー", ElementsAre(5), "")),
                  Tags({}), Eq(std::nullopt))));

  EXPECT_THAT(lexicon["R・マドリード"],
              ElementsAre(FieldsAre(
                  ElementsAre(FieldsAre("れある", ElementsAre(0), ""),
                              FieldsAre("まどりーど", ElementsAre(3), "")),
                  Tags({}), Eq(std::nullopt))));

  EXPECT_THAT(
      lexicon["special"],
      ElementsAre(FieldsAre(ElementsAre(FieldsAre("sil-s", ElementsAre(), ""),
                                        FieldsAre("∅", ElementsAre(), ""),
                                        FieldsAre("sil-m", ElementsAre(), ""),
                                        FieldsAre("sil-l", ElementsAre(), "")),
                            Tags({}), Eq(std::nullopt))));

  EXPECT_TRUE(lexicon.Contains("有鱗", "ゆーりん"));
  EXPECT_FALSE(lexicon.Contains("unknown", "ゆーりん"));
  EXPECT_FALSE(lexicon.Contains("有鱗", "ゆ"));

  // This entry has 2 pron parts. The `Contains` method should
  // return false when only the first pron part matches.
  EXPECT_FALSE(lexicon.Contains("R・マドリード", "れある"));

  EXPECT_THAT(
      lexicon.PredictiveSearch("日"),
      ElementsAre(
          FieldsAre(
              "日",
              ElementsAre(
                  FieldsAre(ElementsAre(FieldsAre("ひ", ElementsAre(0, 1), "")),
                            Tags({}), Eq(std::nullopt)),
                  FieldsAre(ElementsAre(FieldsAre("にち", ElementsAre(1), "")),
                            Tags({}), Eq(std::nullopt)))),
          FieldsAre("日曜日", ElementsAre(FieldsAre(
                                  ElementsAre(FieldsAre("にちよーび",
                                                        ElementsAre(3), "")),
                                  Tags({}), Eq(std::nullopt))))));

  EXPECT_THAT(
      lexicon.PrefixSearch("日曜日a"),
      ElementsAre(
          FieldsAre(
              "日",
              ElementsAre(
                  FieldsAre(ElementsAre(FieldsAre("ひ", ElementsAre(0, 1), "")),
                            Tags({}), Eq(std::nullopt)),
                  FieldsAre(ElementsAre(FieldsAre("にち", ElementsAre(1), "")),
                            Tags({}), Eq(std::nullopt)))),
          FieldsAre("日曜日", ElementsAre(FieldsAre(
                                  ElementsAre(FieldsAre("にちよーび",
                                                        ElementsAre(3), "")),
                                  Tags({}), Eq(std::nullopt))))));

  EXPECT_THAT(lexicon["17"],
              ElementsAre(FieldsAre(
                  ElementsAre(FieldsAre("じゅー", ElementsAre(1), "十"),
                              FieldsAre("しち", ElementsAre(2), "七")),
                  Tags({}), Eq(std::nullopt))));

  EXPECT_EQ(lexicon.size(), 8);
}

TEST(HamlexJapaneseLexiconTest, UseReading) {
  ABSL_ASSERT_OK_AND_ASSIGN(
      const HamlexJapaneseLexicon lexicon,
      BuildHamlexJapaneseLexicon(GetBasicDictionary(),
                                 /*use_reading_instead_of_pron=*/true));
  EXPECT_THAT(lexicon["有鱗"],
              ElementsAre(FieldsAre(
                  ElementsAre(FieldsAre("ゆうりん", ElementsAre(3), "")),
                  Tags({}), Eq(std::nullopt))));
  EXPECT_THAT(lexicon["!"],
              ElementsAre(FieldsAre(
                  ElementsAre(FieldsAre("かんたんふ", ElementsAre(), "")),
                  Tags({JapaneseDictionaryTag::VERBATIM,
                        JapaneseDictionaryTag::EMOJI_CONCISE}),
                  Eq(std::nullopt))));
}

TEST(HamlexJapaneseLexiconTest, FromString) {
  flatbuffers::FlatBufferBuilder fbb;
  ABSL_ASSERT_OK_AND_ASSIGN(
      const flatbuffers::Offset<HamlexJapaneseLexiconDataFb> data,
      CompileJapaneseLexicon(fbb, GetBasicDictionary()));
  fbb.Finish(data);
  absl::string_view data_str_view{
      reinterpret_cast<const char*>(fbb.GetBufferPointer()), fbb.GetSize()};
  {
    ABSL_ASSERT_OK_AND_ASSIGN(
        const auto lexicon,
        HamlexJapaneseLexicon::From(std::string(data_str_view)));
    EXPECT_TRUE(lexicon.Contains("日", "にち"));
  }
  {
    ABSL_ASSERT_OK_AND_ASSIGN(
        const auto lexicon, HamlexJapaneseLexicon::From(
                                std::make_unique<std::string>(data_str_view)));
    EXPECT_TRUE(lexicon.Contains("日", "にち"));
  }
}

TEST(HamlexJapaneseLexiconTest, QueryResults) {
  ABSL_ASSERT_OK_AND_ASSIGN(const HamlexJapaneseLexicon lexicon,
                            BuildHamlexJapaneseLexicon(GetBasicDictionary()));
  const HamlexJapaneseLexicon::QueryResults results =
      lexicon.PredictiveSearch("日");

  EXPECT_FALSE(results.empty());
  EXPECT_EQ(results.size(), 2);

  HamlexJapaneseLexicon::Iterator it = results.begin();
  EXPECT_EQ((*(it++)).spelling, "日");  // `it++` returns a `ValueProxy`.
  EXPECT_EQ((*it).spelling, "日曜日");
  EXPECT_EQ((*(*it).entries.begin()).pronunciation.size(), 1);

  std::ostringstream os;
  os << results;
  EXPECT_EQ(
      os.str(),
      R"(spelling: "日" entries: [ { pron_parts { pron: "ひ" lex_accent_type: [0, 1] } }, { pron_parts { pron: "にち" lex_accent_type: 1 } }]
spelling: "日曜日" entries: [ { pron_parts { pron: "にちよーび" lex_accent_type: 3 } }])");
}

TEST(HamlexJapaneseLexiconTest, WithMecabContextInfo) {
  ABSL_ASSERT_OK_AND_ASSIGN(
      const HamlexJapaneseLexicon lexicon,
      BuildHamlexJapaneseLexicon(GetBasicDictionary(),
                                 /*use_reading_instead_of_pron=*/false,
                                 /*populate_mecab_context_info=*/true));
  EXPECT_THAT(lexicon["有鱗"],
              ElementsAre(FieldsAre(
                  ElementsAre(FieldsAre("ゆーりん", ElementsAre(3), "")),
                  Tags({}), Eq(std::nullopt))));
  EXPECT_THAT(lexicon["!"],
              ElementsAre(FieldsAre(
                  ElementsAre(FieldsAre("かんたんふ", ElementsAre(), "")),
                  Tags({JapaneseDictionaryTag::VERBATIM,
                        JapaneseDictionaryTag::EMOJI_CONCISE}),
                  Eq(std::nullopt))));
  EXPECT_THAT(lexicon["NHK"],
              ElementsAre(FieldsAre(
                  ElementsAre(FieldsAre("えぬえちけー", ElementsAre(5), "")),
                  Tags({}), Optional(FieldsAre(-3056, 14808, 7378)))));
}

TEST(HamlexJapaneseLexiconTest, Empty) {
  ABSL_ASSERT_OK_AND_ASSIGN(
      const HamlexJapaneseLexicon lexicon,
      BuildHamlexJapaneseLexicon(mecari::TextDictionary::default_instance()));
  EXPECT_THAT(lexicon["a"], IsEmpty());
}

}  // namespace
}  // namespace mecari
