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

#ifndef MECARI_COUNTER_SUFFIX_SUFFIX_WORD_VERBALIZER_RULES_PROTO_TO_FB_H_
#define MECARI_COUNTER_SUFFIX_SUFFIX_WORD_VERBALIZER_RULES_PROTO_TO_FB_H_

#include "absl/status/statusor.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "flatbuffers/flatbuffers.h"
#include "mecari/counter_suffix/suffix_word_verbalizer_rules.lite.fbs.h"
#include "mecari/counter_suffix/suffix_word_verbalizer_rules.pb.h"
#include "mecari/pron_type.h"

namespace mecari::counter_suffix {

// Converts SuffixWordVerbalizerRules proto to the corresponding FlatBuffer.
absl::StatusOr<flatbuffers::Offset<SuffixWordVerbalizerRules>> ToFlatBuffer(
    flatbuffers::FlatBufferBuilder* fbb,
    const fbsproto::SuffixWordVerbalizerRules& proto, PronType pron_type);

}  // namespace mecari::counter_suffix

#endif  // MECARI_COUNTER_SUFFIX_SUFFIX_WORD_VERBALIZER_RULES_PROTO_TO_FB_H_
