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

#include <string>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/foreign_script/foreign_to_kana/tools/g2p_vocabulary_builder.h"
#include "mecari/foreign_script/foreign_to_kana/vocabulary/g2p_vocabulary.lite.fbs.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari::foreign_to_kana {
namespace {

using ::testing::UnorderedElementsAre;

TEST(G2PVocabularyTest, LoadTrainedModel) {
  flatbuffers::FlatBufferBuilder fbb;
  ABSL_ASSERT_OK_AND_ASSIGN(
      flatbuffers::Offset<G2PVocabularyFb> g2p_vocab_offset,
      tools::BuildG2PVocabularyFb(fbb, {
                                           {"t", {{"t", 1.0f}, {"to", 0.5f}}},
                                           {"e", {{"e", 1.0f}}},
                                           {"s", {{"s", 1.0f}, {"su", 0.25f}}},
                                       }));
  fbb.Finish(g2p_vocab_offset);
  const G2PVocabularyFb* vocab_fb =
      flatbuffers::GetRoot<G2PVocabularyFb>(fbb.GetBufferPointer());
  ABSL_ASSERT_OK_AND_ASSIGN(auto vocab, G2PVocabulary::From(vocab_fb));

  // The builder stores log(p) - log(max_p) for each span's entries.
  // Top-ranked candidates get 0.0; others get a negative value.
  auto to_vector = [](G2PVocabulary::EntriesRange range) {
    std::vector<G2PVocabulary::Entry> result;
    for (const auto& entry : range) {
      result.push_back(entry);
    }
    return result;
  };

  EXPECT_THAT(to_vector(vocab.Lookup("t")),
              UnorderedElementsAre(G2PVocabulary::Entry{.romaji = "t"},
                                   G2PVocabulary::Entry{.romaji = "to"}));
  EXPECT_THAT(to_vector(vocab.Lookup("e")),
              UnorderedElementsAre(G2PVocabulary::Entry{.romaji = "e"}));
  EXPECT_THAT(to_vector(vocab.Lookup("s")),
              UnorderedElementsAre(G2PVocabulary::Entry{.romaji = "s"},
                                   G2PVocabulary::Entry{.romaji = "su"}));
  EXPECT_THAT(to_vector(vocab.Lookup("x")), UnorderedElementsAre());
}

}  // namespace
}  // namespace mecari::foreign_to_kana
