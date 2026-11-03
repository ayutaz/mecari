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

#ifndef MECARI_JAPANESE_MORAS_H_
#define MECARI_JAPANESE_MORAS_H_

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

#include "absl/strings/string_view.h"

namespace mecari {

// Iterates over hiragana or katakana mora of a string.
class MoraIterator {
 public:
  using iterator_category = std::input_iterator_tag;
  using value_type = absl::string_view;
  using reference = value_type&;
  using pointer = void;
  using difference_type = int;

  enum NonMoraHandling : uint8_t {
    // Omits non-mora parts of the string.
    kOmitNonMora,

    // Yields non-mora parts of the string as individual code points.
    kYieldNonMoraAsIndividualCodePoints,

    // Yields non-mora parts of the string as contiguous spans.
    kYieldNonMoraAsContiguousSpans,
  };

  // `non_mora_handling` controls how non-mora parts are yielded.
  explicit MoraIterator(absl::string_view input,
                        NonMoraHandling non_mora_handling)
      : input_(input), non_mora_handling_(non_mora_handling) {
    Next();
  }

  // end iterator
  MoraIterator() = default;

  absl::string_view operator*() const { return cur_; }

  MoraIterator& operator++() {
    Next();
    return *this;
  }

  MoraIterator operator++(int) {
    MoraIterator result = *this;
    Next();
    return result;
  }

  bool operator==(const MoraIterator& other) const {
    return input_.data() == other.input_.data();
  }
  bool operator!=(const MoraIterator& other) const { return !(*this == other); }

  bool AtEnd() const { return input_.data() == nullptr; }

 private:
  void Next();

  absl::string_view input_;
  absl::string_view cur_;
  NonMoraHandling non_mora_handling_;
};

static_assert(std::input_iterator<MoraIterator>);

// Splits the given hiragana or katakana `pron` into moras.
// Sets `keep_all_chars` true to keep non-pron characters in the result.
inline std::vector<absl::string_view> SplitIntoMoras(
    absl::string_view pron, MoraIterator::NonMoraHandling non_mora_handling =
                                MoraIterator::kOmitNonMora) {
  return std::vector<absl::string_view>{MoraIterator{pron, non_mora_handling},
                                        MoraIterator{}};
}

// Returns the number of moras in a hiragana or katakana `pron`.
inline size_t LengthInMora(absl::string_view pron) {
  MoraIterator it{pron, MoraIterator::kOmitNonMora};
  size_t result = 0;
  for (; !it.AtEnd(); ++it) {
    ++result;
  }
  return result;
}

// Splits into moras and appends the results to the given vector.
// If the given vector already contains moras, this method may attach
// yoon to the last one.
void AppendAsMoras(absl::string_view pron, bool keep_all_chars,
                   std::vector<std::string>* results);

}  // namespace mecari

#endif  // MECARI_JAPANESE_MORAS_H_
