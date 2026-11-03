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

#ifndef MECARI_JAPANESE_FEATURE_EXTRACTOR_DATA_MANIP_H_
#define MECARI_JAPANESE_FEATURE_EXTRACTOR_DATA_MANIP_H_

#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "flatbuffers/flatbuffers.h"
#include "mecari/japanese_feature_extractor_config.lite.fbs.h"
#include "mecari/japanese_feature_extractor_config.pb.h"

namespace mecari {

flatbuffers::Offset<JapaneseFeatureExtractorConfig> FromProto(
    flatbuffers::FlatBufferBuilder* fbb,
    const fbsproto::JapaneseFeatureExtractorConfig& proto);

flatbuffers::Offset<JapaneseFeatureExtractorConfig> Copy(
    flatbuffers::FlatBufferBuilder* fbb,
    const JapaneseFeatureExtractorConfig* data);

}  // namespace mecari

#endif  // MECARI_JAPANESE_FEATURE_EXTRACTOR_DATA_MANIP_H_
