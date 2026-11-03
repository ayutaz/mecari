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

#include "mecari/path_constraint.h"

#include "google/protobuf/repeated_ptr_field.h"
#include "mecari/corpus.pb.h"
#include "mecari/special_prons.h"

namespace mecari {

bool TokenHasConstraint(const Token& token) {
  if (token.token_type() != Token::COMPOUND) return true;
  if (!token.semiotic_types().empty()) return true;
  const google::protobuf::RepeatedPtrField<Token::PronPart>& pron_parts =
      token.pron_parts();
  return !(pron_parts.empty() ||
           (pron_parts.size() == 1 && (pron_parts[0].pron().empty() ||
                                       pron_parts[0].pron() == kUnkPron)));
}

bool SentenceHasConstraint(const AnnotatedSentence& annotation) {
  return annotation.tokens_size() != 1 ||
         TokenHasConstraint(annotation.tokens(0));
}

}  // namespace mecari
