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

#ifndef MECARI_WEB_DEMO_WASM_ICU_INIT_H_
#define MECARI_WEB_DEMO_WASM_ICU_INIT_H_

#include "absl/status/status.h"

namespace mecari::web_demo {

// Initializes ICU common data for standalone / WebAssembly builds that embed a
// custom-sliced ICU archive (`MECARI_EMBED_WASM_ICU_DATA`) instead of loading
// `icudt*.dat` from filesystem runfiles. Safe to call multiple times.
absl::Status EnsureIcuDataInitialized();

}  // namespace mecari::web_demo

#endif  // MECARI_WEB_DEMO_WASM_ICU_INIT_H_
