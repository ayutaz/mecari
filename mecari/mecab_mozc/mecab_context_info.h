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

#ifndef MECARI_MECAB_MOZC_MECAB_CONTEXT_INFO_H_
#define MECARI_MECAB_MOZC_MECAB_CONTEXT_INFO_H_

#include <cstdint>
#include <iosfwd>
#include <ostream>
#include <string>

namespace mecari {

struct DictionaryMecabContextInfo {
  int16_t cost;
  uint32_t lid, rid;
};

std::ostream& operator<<(std::ostream& os,
                         const DictionaryMecabContextInfo& entry);

}  // namespace mecari

#endif  // MECARI_MECAB_MOZC_MECAB_CONTEXT_INFO_H_
