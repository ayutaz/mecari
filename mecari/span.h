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

#ifndef MECARI_SPAN_H_
#define MECARI_SPAN_H_

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>

#include "absl/strings/str_cat.h"

namespace mecari {

struct Span {
  static Span Build(int begin_ws, int begin, int end) {
    Span span;
    span.begin_ws = begin_ws;
    span.begin = begin;
    span.end = end;
    return span;
  }

  static Span Merge(const Span& begin_span, const Span& end_span) {
    Span result;
    result.begin_ws = begin_span.begin_ws;
    result.begin = begin_span.begin;
    result.end = end_span.end;
    return result;
  }

  // Begin index, includes leading whitespace.
  std::uint32_t begin_ws = 0;

  // Begin index, excludes leading whitespace.
  std::uint32_t begin = 0;

  // Exclusive end index.
  std::uint32_t end = 0;

  // Size, including leading whitespaces.
  std::size_t size_ws() const { return end - begin_ws; }

  // Size, excluding leading whitespaces.
  std::size_t size() const { return end - begin; }

  bool found() const { return end != 0; }
  static Span NotFound() { return Span(); }

  explicit operator std::string() const {
    return absl::StrCat("{", begin_ws, " ", begin, " ", end, "}");
  }
};

inline std::ostream& operator<<(std::ostream& out, const Span& span) {
  return out << std::string(span);
}

}  // namespace mecari

#endif  // MECARI_SPAN_H_
