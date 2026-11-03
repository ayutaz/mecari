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

#ifndef MECARI_LEXICON_FIELD_DECODERS_JAPANESE_MECAB_CONTEXT_INFO_DECODER_H_
#define MECARI_LEXICON_FIELD_DECODERS_JAPANESE_MECAB_CONTEXT_INFO_DECODER_H_

#include <cstdint>

#include "absl/strings/string_view.h"
#include "mecari/mecab_mozc/mecab_context_info.h"
#include "subako_nlp/hamlex/decoders/varint32_decoder.h"

namespace mecari {

// Decodes a MecabContextInfo encoded as 3 varints
class JapaneseMecabContextInfoDecoder {
 public:
  using value_type = DictionaryMecabContextInfo;

  value_type Decode(absl::string_view& data) const {
    const auto cost = static_cast<int16_t>(
        subako_nlp::hamlex::Varint32Decoder{}.Decode(data));
    const uint32_t lid = subako_nlp::hamlex::Varint32Decoder{}.Decode(data);
    const uint32_t rid = subako_nlp::hamlex::Varint32Decoder{}.Decode(data);
    return {cost, lid, rid};
  }
};

}  // namespace mecari

#endif  // MECARI_LEXICON_FIELD_DECODERS_JAPANESE_MECAB_CONTEXT_INFO_DECODER_H_
