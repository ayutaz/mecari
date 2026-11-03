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

#ifndef MECARI_PRON_CONVERTER_PRON_ALIGNER_DATA_FILE_LOADER_H_
#define MECARI_PRON_CONVERTER_PRON_ALIGNER_DATA_FILE_LOADER_H_

#include <memory>
#include <string>
#include <utility>

#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/pron_converter/pron_aligner_data.h"

namespace mecari::japanese_pron_aligner {

// Owns `PronAlignerData` together with its backing FlatBuffer byte buffer.
class OwnedPronAlignerData {
 public:
  static absl::StatusOr<OwnedPronAlignerData> Build(
      std::unique_ptr<std::string> buffer);

  OwnedPronAlignerData(OwnedPronAlignerData&&) noexcept = default;
  OwnedPronAlignerData& operator=(OwnedPronAlignerData&&) noexcept = default;

  const PronAlignerData& data() const { return data_; }

 private:
  OwnedPronAlignerData(std::unique_ptr<std::string> buffer,
                       PronAlignerData data)
      : buffer_(std::move(buffer)), data_(std::move(data)) {}

  // Stored in a unique_ptr so that moves do not invalidate pointers into this
  // buffer due to small string optimization.
  std::unique_ptr<std::string> buffer_;
  PronAlignerData data_;
};

// Loads `PronAlignerData` from a FlatBuffer file.
absl::StatusOr<OwnedPronAlignerData> LoadPronAlignerDataFromFile(
    absl::string_view filename);

}  // namespace mecari::japanese_pron_aligner

#endif  // MECARI_PRON_CONVERTER_PRON_ALIGNER_DATA_FILE_LOADER_H_
