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

#ifndef MECARI_MECAB_MOZC_TRANSITION_MATRIX_BUILD_FROM_MECAB_H_
#define MECARI_MECAB_MOZC_TRANSITION_MATRIX_BUILD_FROM_MECAB_H_

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "flatbuffers/flatbuffers.h"
#include "mecari/mecab_mozc/transition_matrix.lite.fbs.h"

namespace mecari {

// Loads transition matrix from MeCab UniDic.
//
// `matrix_def_file` can be in the `.def`, `.bin`, or `.bin.xz` format.
// `unk_def_file` must be in the `.def` format.
// TODO: Support BuildFromMozcFile;
absl::StatusOr<flatbuffers::Offset<TransitionMatrixData>>
BuildTransitionMatrixFromMeCabFiles(absl::string_view matrix_def_file,
                                    absl::string_view unk_def_file,
                                    flatbuffers::FlatBufferBuilder* fbb);

absl::StatusOr<flatbuffers::Offset<TransitionMatrixData>>
BuildTransitionMatrixFromMozcConnectionSingleColumnTxt(
    absl::string_view connection_single_column_txt_path,
    flatbuffers::FlatBufferBuilder& fbb);

}  // namespace mecari

#endif  // MECARI_MECAB_MOZC_TRANSITION_MATRIX_BUILD_FROM_MECAB_H_
