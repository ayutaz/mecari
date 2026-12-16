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
#include <utility>

#include "absl/algorithm/container.h"
#include "absl/functional/function_ref.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/util/status/ret_check.h"
#include "mecari/corpus.pb.h"
#include "mecari/lexicon/builder/compile_japanese_lexicon_stats.pb.h"
#include "mecari/lexicon/builder/japanese_lexicon_builder.h"
#include "mecari/lexicon/builder/japanese_lexicon_normalizer.h"
#include "mecari/lexicon/japanese_lexicon_data.lite.fbs.h"
#include "subako_nlp/textproto/textproto_print.h"
#include "subako_nlp/unicode/utf8_decode.h"

namespace mecari {
namespace {
using ::subako_nlp::IsStructurallyValidUtf8;
}

JapaneseDictionaryBuilder::JapaneseDictionaryBuilder(
    bool populate_mecab_context_info)
    : populate_mecab_context_info_(populate_mecab_context_info) {}

absl::Status JapaneseDictionaryBuilder::Add(const Token& token) {
  using ::subako_nlp::SingleLineUtf8TextProto;
  RET_CHECK(IsStructurallyValidUtf8(token.surface()))
      << SingleLineUtf8TextProto(token);
  RET_CHECK(!token.surface().empty()) << SingleLineUtf8TextProto(token);
  RET_CHECK(!token.pron_parts().empty()) << SingleLineUtf8TextProto(token);
  RET_CHECK(!token.pron_parts(0).pron().empty())
      << SingleLineUtf8TextProto(token);

  // Populate surface, pron, lex_accent_type, keihan_lex_accent, cost, lid and
  // rid.
  Token normalized;
  normalized.set_surface(token.surface());
  for (const auto& pron_part : token.pron_parts()) {
    RET_CHECK(IsStructurallyValidUtf8(pron_part.pron()));
    auto& normalized_pron_part = *normalized.add_pron_parts();
    normalized_pron_part.set_pron(pron_part.pron());
    *(normalized_pron_part.mutable_lex_accent_type()) =
        pron_part.lex_accent_type();
    *(normalized_pron_part.mutable_keihan_lex_accent()) =
        pron_part.keihan_lex_accent();
    if (!pron_part.spelling().empty()) {
      RET_CHECK(IsStructurallyValidUtf8(pron_part.spelling()));
      normalized_pron_part.set_spelling(pron_part.spelling());
    }
  }

  if (!token.tags().empty()) normalized.mutable_tags()->CopyFrom(token.tags());

  if (populate_mecab_context_info_) {
    normalized.set_cost(token.cost());
    normalized.set_lid(token.lid());
    normalized.set_rid(token.rid());
  }

  *text_dictionary_.add_entries() = std::move(normalized);
  return absl::OkStatus();
}

absl::Status JapaneseDictionaryBuilder::Add(
    absl::string_view surface, absl::string_view pron,
    std::initializer_list<std::uint8_t> accent_type) {
  Token token;
  token.set_surface(surface.data(), surface.size());
  auto& pron_part = *token.add_pron_parts();
  pron_part.set_pron(pron.data(), pron.size());
  if (accent_type.size() > 0)
    absl::c_copy(accent_type, google::protobuf::RepeatedFieldBackInserter(
                                  pron_part.mutable_lex_accent_type()));
  return Add(token);
}

absl::Status JapaneseDictionaryBuilder::AddWithTags(
    absl::string_view surface, absl::string_view pron,
    std::initializer_list<Token::DictionaryTag> tags) {
  Token token;
  token.set_surface(surface.data(), surface.size());
  auto& pron_part = *token.add_pron_parts();
  pron_part.set_pron(pron.data(), pron.size());
  token.mutable_tags()->Reserve(tags.size());
  for (const auto tag : tags) token.add_tags(tag);
  return Add(token);
}

absl::StatusOr<flatbuffers::Offset<HamlexJapaneseLexiconDataFb>>
JapaneseDictionaryBuilder::Build(
    flatbuffers::FlatBufferBuilder* fbb,
    absl::FunctionRef<bool(absl::string_view surface)> filter,
    CompileJapaneseLexiconStats* stats) const {
  RET_CHECK_NE(fbb, nullptr);

  return CompileJapaneseLexicon(
      *fbb, text_dictionary_, /*use_reading_instead_of_pron=*/false,
      /*populate_mecab_context_info=*/populate_mecab_context_info_, filter,
      stats);
}

// static
absl::StatusOr<flatbuffers::Offset<HamlexJapaneseLexiconDataFb>>
JapaneseDictionaryBuilder::Build(const TextDictionary& text_dictionary,
                                 flatbuffers::FlatBufferBuilder* fbb,
                                 bool populate_mecab_context_info,
                                 CompileJapaneseLexiconStats* stats) {
  JapaneseDictionaryBuilder builder(populate_mecab_context_info);
  for (const auto& entry : text_dictionary.entries()) {
    ABSL_RETURN_IF_ERROR(builder.Add(entry));
  }
  return builder.Build(fbb, &JapaneseLexiconSurfaceNoFilter, stats);
}

}  // namespace mecari
