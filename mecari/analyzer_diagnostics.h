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

#ifndef MECARI_ANALYZER_DIAGNOSTICS_H_
#define MECARI_ANALYZER_DIAGNOSTICS_H_

#include <string>
#include <utility>
#include <vector>

#include "absl/strings/string_view.h"
#include "absl/types/source_location.h"

namespace mecari {

struct AnalyzerDiagnostics {
  // A section is a list of diagnostic messages logically group together.
  struct Section {
    std::string title;

    struct Message {
      std::string message;
      absl::SourceLocation source_location;
    };

    std::vector<Message> messages;

    std::string& AddMessage(std::string&& message,
                            absl::SourceLocation source_location =
                                absl::SourceLocation::current()) {
      messages.push_back(Message{std::move(message), source_location});
      return messages.back().message;
    }

    std::string& AddMessage(absl::string_view message,
                            absl::SourceLocation source_location =
                                absl::SourceLocation::current()) {
      messages.push_back(Message{std::string(message), source_location});
      return messages.back().message;
    }

    std::string& AddMessage(absl::SourceLocation source_location =
                                absl::SourceLocation::current()) {
      return AddMessage(std::string(), source_location);
    }
  };

  std::vector<Section> sections;
};

}  // namespace mecari

#endif  // MECARI_ANALYZER_DIAGNOSTICS_H_
