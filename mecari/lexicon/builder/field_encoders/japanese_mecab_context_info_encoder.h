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

#ifndef MECARI_LEXICON_BUILDER_FIELD_ENCODERS_JAPANESE_MECAB_CONTEXT_INFO_ENCODER_H_
#define MECARI_LEXICON_BUILDER_FIELD_ENCODERS_JAPANESE_MECAB_CONTEXT_INFO_ENCODER_H_

#include <string>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "mecari/mecab_mozc/mecab_context_info.h"
#include "subako_nlp/hamlex/builder/encoders/varint32_encoder.h"

namespace mecari {

// Encodes a MecabContextInfo as 3 varints
class JapaneseMecabContextInfoEncoder {
 public:
  using value_type = DictionaryMecabContextInfo;

  absl::Status Encode(DictionaryMecabContextInfo value,
                      std::string& out) const {
    subako_nlp::hamlex::Varint32Encoder encoder;
    ABSL_RETURN_IF_ERROR(encoder.Encode(value.cost, out));
    ABSL_RETURN_IF_ERROR(encoder.Encode(value.lid, out));
    return encoder.Encode(value.rid, out);
  }
};

}  // namespace mecari

#endif  // MECARI_LEXICON_BUILDER_FIELD_ENCODERS_JAPANESE_MECAB_CONTEXT_INFO_ENCODER_H_
