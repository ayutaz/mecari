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

#include "mecari/foreign_script/foreign_to_kana/romaji_to_hiragana_data.h"

#include "absl/base/no_destructor.h"
#include "absl/log/check.h"
#include "absl/status/statusor.h"
#include "flatbuffers/buffer.h"
#include "mecari/foreign_script/foreign_to_kana/romaji_to_hiragana_data_embed.h"
#include "mecari/foreign_script/foreign_to_kana/short_string_prefix_map.h"
#include "mecari/foreign_script/foreign_to_kana/short_string_prefix_map.lite.fbs.h"

namespace mecari::foreign_to_kana {

const ShortStringPrefixMap& GetEmbeddedRomajiToHiraganaData() {
  static const absl::NoDestructor<ShortStringPrefixMap> kData(
      ShortStringPrefixMap::Create(
          flatbuffers::GetRoot<ShortStringPrefixMapDataFb>(
              romaji_to_hiragana_data_embed_create()[0].data))
          .value());  // NOLINT(google3-runtime-unchecked-statusor-access)
  return *kData;
}

}  // namespace mecari::foreign_to_kana
