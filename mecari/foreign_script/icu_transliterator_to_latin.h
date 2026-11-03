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

#ifndef MECARI_FOREIGN_SCRIPT_ICU_TRANSLITERATOR_TO_LATIN_H_
#define MECARI_FOREIGN_SCRIPT_ICU_TRANSLITERATOR_TO_LATIN_H_

#include <memory>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "unicode/translit.h"
#include "unicode/uniset.h"

namespace mecari {

class IcuTransliteratorToLatin {
 public:
  // Creates an instance of the transliterator.
  // Construction is expensive. Constructed instances are thread-safe.
  //
  // Arguments:
  // * supported_latin_set: output character class, e.g. "[a-z]".
  //   See UnicodeSet constructor for more details on the format.
  static absl::StatusOr<std::unique_ptr<IcuTransliteratorToLatin>> Build(
      absl::string_view supported_latin_set);

  // Transliterates the input to the target latin set.
  // Appends results to the given `out` vector.
  absl::Status Transliterate(absl::string_view input,
                             std::vector<std::string>* out) const;

 private:
  IcuTransliteratorToLatin(
      std::unique_ptr<const icu::UnicodeSet> output_set,
      std::unique_ptr<const icu::Transliterator> transliterator);

  const std::unique_ptr<const icu::UnicodeSet> output_set_;
  const std::unique_ptr<const icu::Transliterator> transliterator_;
};

}  // namespace mecari

#endif  // MECARI_FOREIGN_SCRIPT_ICU_TRANSLITERATOR_TO_LATIN_H_
