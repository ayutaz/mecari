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

#include "mecari/pitch_accent/japanese_accent_feature_extractor_data_manip.h"

#include "absl/log/check.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor_config.lite.fbs.h"
#include "mecari/pitch_accent/japanese_accent_feature_extractor_config.pb.h"

namespace mecari {

flatbuffers::Offset<JapaneseAccentFeatureExtractorConfig> FromProto(
    flatbuffers::FlatBufferBuilder* fbb,
    const fbsproto::JapaneseAccentFeatureExtractorConfig& proto) {
  return CreateJapaneseAccentFeatureExtractorConfig(*fbb, proto.version(),
                                                    proto.accent_system());
}

flatbuffers::Offset<JapaneseAccentFeatureExtractorConfig> Copy(
    flatbuffers::FlatBufferBuilder* fbb,
    const JapaneseAccentFeatureExtractorConfig* data) {
  CHECK_NE(data, nullptr);
  return CreateJapaneseAccentFeatureExtractorConfig(*fbb, data->version(),
                                                    data->accent_system());
}

}  // namespace mecari
