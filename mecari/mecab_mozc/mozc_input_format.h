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

#ifndef MECARI_MECAB_MOZC_MOZC_INPUT_FORMAT_H_
#define MECARI_MECAB_MOZC_MOZC_INPUT_FORMAT_H_

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"

namespace mecari {

// Parses an annotated sentence in a Mozc-like constraints format:
// `|` forces a boundary.
// `_` forces a non-boundary.
// `{token:reading}` to specify the reading (any sub-segmentation).
// `{*token:reading}` to specify the reading and segmentation.
absl::Status ParseMozcInputFormat(absl::string_view text,
                                  AnnotatedSentence* corpus);
absl::StatusOr<AnnotatedSentence> ParseMozcInputFormat(absl::string_view text);

}  // namespace mecari

#endif  // MECARI_MECAB_MOZC_MOZC_INPUT_FORMAT_H_
