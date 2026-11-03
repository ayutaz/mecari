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

#ifndef MECARI_TEXT_H_
#define MECARI_TEXT_H_

#include "subako_nlp/unicode/unicode_string.h"

namespace mecari {

// An alias for internal use within the Mecari codebase.
// Eventually, this will be renamed to `UnicodeString`.
// Try to use `auto` if you access it in client codebases to minimize migration
// churn.
using Text = ::subako_nlp::UnicodeString;
using TextSlice = ::subako_nlp::UnicodeStringSlice;

}  // namespace mecari

#endif  // MECARI_TEXT_H_
