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

#ifndef MECARI_TESTING_PARSE_TEXT_PROTO_H_
#define MECARI_TESTING_PARSE_TEXT_PROTO_H_

#include <string>

#include "absl/log/check.h"
#include "absl/strings/string_view.h"
#include "subako_nlp/textproto/textproto_parse.h"

namespace mecari {

class ParseTextProtoHelper {
 public:
  explicit ParseTextProtoHelper(absl::string_view input) : input_(input) {}

  template <typename T>
  operator T() const {  // NOLINT(google-explicit-constructor)
    T msg;
    QCHECK_OK(subako_nlp::ParseProtoTextFormat(input_, &msg));
    return msg;
  }

 private:
  std::string input_;
};

inline ParseTextProtoHelper ParseTextProtoOrDie(absl::string_view input) {
  return ParseTextProtoHelper(input);
}

template <typename T>
T ParseTextProtoOrDie(absl::string_view input) {
  T msg;
  QCHECK_OK(subako_nlp::ParseProtoTextFormat(input, &msg));
  return msg;
}

}  // namespace mecari

#endif  // MECARI_TESTING_PARSE_TEXT_PROTO_H_
