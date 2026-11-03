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

#ifndef MECARI_TESTING_TOKENS_H_
#define MECARI_TESTING_TOKENS_H_

#include <memory>
#include <utility>
#include <vector>

#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"

namespace mecari {

class Tokens {
 public:
  const Token& to_token(absl::string_view pron) {
    auto token = std::make_unique<Token>();
    token->add_pron_parts()->set_pron(pron);
    tokens_.push_back(std::move(token));
    return *tokens_.back();
  }

  const Token& to_token(const Token& token) {
    auto stored_token = std::make_unique<Token>();
    *stored_token = token;
    tokens_.push_back(std::move(stored_token));
    return *tokens_.back();
  }

 private:
  std::vector<std::unique_ptr<Token>> tokens_;
};

}  // namespace mecari

#endif  // MECARI_TESTING_TOKENS_H_
