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

#ifndef MECARI_PRON_CONVERTER_MECARI_PRON_CONVERTER_H_
#define MECARI_PRON_CONVERTER_MECARI_PRON_CONVERTER_H_

#include <string>
#include <vector>

#include "absl/base/attributes.h"
#include "absl/base/nullability.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"

namespace mecari::japanese_pron_converter {

// Converts pronunciations by running the input through a Mecari model.
template <typename AnalyzerT>
class MecariPronConverter {
  using LatticeT = typename AnalyzerT::lattice_type;
  using NodeT = typename LatticeT::value_type;

 public:
  explicit MecariPronConverter(
      const AnalyzerT& analyzer ABSL_ATTRIBUTE_LIFETIME_BOUND)
      : analyzer_(&analyzer) {}

  absl::StatusOr<std::string> Convert(absl::string_view text,
                                      absl::string_view pron) const {
    AnnotatedSentence input;
    Token& token = *input.add_tokens();
    token.set_surface(text);
    token.add_pron_parts()->set_pron(pron);
    token.set_token_type(Token::COMPOUND);

    LatticeT lattice;
    ABSL_ASSIGN_OR_RETURN(
        std::vector<NodeT*> nodes,
        analyzer_->Analyze(input, &lattice, /*diagnostics=*/nullptr));
    std::string output;
    for (const NodeT* node : nodes) {
      for (const auto& subnode : node->subnodes) {
        absl::StrAppend(&output, subnode.pron());
      }
    }
    return output;
  }

 private:
  const AnalyzerT* absl_nonnull analyzer_;
};

}  // namespace mecari::japanese_pron_converter

#endif  // MECARI_PRON_CONVERTER_MECARI_PRON_CONVERTER_H_
