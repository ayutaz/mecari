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

#ifndef MECARI_SEMIOTIC_URL_MATCHER_H_
#define MECARI_SEMIOTIC_URL_MATCHER_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "absl/strings/string_view.h"
#include "mecari/text.h"

namespace mecari {

struct UrlSpan {
  enum Type : std::uint8_t {
    NONE = 0,
    URL_SCHEME = 1,               // ":"
    URL_USER = 2,                 // "user@",
    URL_DOMAIN = 3,               // abc.google.com
    URL_IP = 4,                   // IPv4 or IPv6
    URL_MAC = 5,                  // IPv4 or IPv6
    URL_PORT = 6,                 // ":443"
    URL_PATH_QUERY_FRAGMENT = 7,  // "/?a=1#fragment"
  };

  explicit UrlSpan(Type type, std::size_t begin, std::size_t end) noexcept
      : type(type), begin(begin), end(end) {}

  Type type;

  std::string DebugString(const Text& text) const;

  // Code point indices.
  std::size_t begin;
  std::size_t end;  // exclusive
};

absl::string_view UrlSpanTypeString(UrlSpan::Type type);

// Finds URL-looking spans in text. Used to provide features to the ML model.
std::vector<UrlSpan> FindUrls(const Text& text);

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_URL_MATCHER_H_
