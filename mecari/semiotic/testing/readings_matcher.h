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

#ifndef MECARI_SEMIOTIC_TESTING_READINGS_MATCHER_H_
#define MECARI_SEMIOTIC_TESTING_READINGS_MATCHER_H_

#include <cstddef>
#include <ostream>
#include <string>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/strings/escaping.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace testing {

template <typename C>
std::vector<absl::string_view> Readings(const C& verbalization) {
  std::vector<absl::string_view> result;
  result.reserve(verbalization.size());
  for (const auto& part : verbalization) {
    result.push_back(part.pron);
  }
  return result;
}

template <typename C>
std::string ReadingsToString(const C& readings) {
  return absl::StrCat(
      "{",
      absl::StrJoin(
          readings, ", ",
          [](std::string* out, const typename C::value_type& reading) {
            absl::StrAppend(out, "\"", absl::Utf8SafeCHexEscape(reading), "\"");
          }),
      "}");
}

template <typename A, typename B>
bool ReadingsEq(const A& a, const B& b) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (a[i] != b[i]) return false;
  }
  return true;
}

class ReadingsMatcher {
 public:
  ReadingsMatcher(std::initializer_list<std::string> expected_readings)
      : expected_readings_(expected_readings) {}

  template <typename T>
  bool MatchAndExplain(const T& actual,
                       ::testing::MatchResultListener* listener) const {
    const auto actual_readings = Readings(actual);
    if (listener->IsInterested()) {
      *listener << "\n    Readings: " << ReadingsToString(actual_readings)
                << "\n";
    }
    return ReadingsEq(actual_readings, expected_readings_);
  }

  void DescribeTo(std::ostream* os) const {
    *os << "== " << ReadingsToString(expected_readings_);
  }

  void DescribeNegationTo(std::ostream* os) const {
    *os << "!= " << ReadingsToString(expected_readings_);
  }

 private:
  const std::vector<std::string> expected_readings_;
};

inline ::testing::PolymorphicMatcher<ReadingsMatcher> ReadingsAre(
    std::initializer_list<std::string> expected_readings) {
  return ::testing::MakePolymorphicMatcher(ReadingsMatcher(expected_readings));
}

}  // namespace testing
}  // namespace mecari

#endif  // MECARI_SEMIOTIC_TESTING_READINGS_MATCHER_H_
