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

#ifndef MECARI_BASE_ANALYZER_H_
#define MECARI_BASE_ANALYZER_H_

#include <cstddef>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/analyzer_diagnostics.h"
#include "mecari/corpus.pb.h"

namespace mecari {

template <typename LatticeT>
class BaseAnalyzer {
 public:
  using lattice_type = LatticeT;
  using NodeT = typename LatticeT::value_type;

  virtual ~BaseAnalyzer() = default;

  virtual absl::Status status() const = 0;

  // Populates nodes with the partial or full annotations in `annotation`.
  // when `unknown_tokens` is passed, OOV nodes which are added for making
  // a complete lattice are aggregated.
  virtual absl::Status PopulateNodes(
      const AnnotatedSentence& annotation, LatticeT* lattice,
      TextDictionary* unknown_tokens,
      AnalyzerDiagnostics* diagnostics) const = 0;

  // Populates nodes. lattice->SetText() must be called in advance.
  virtual absl::Status PopulateNodes(
      LatticeT* lattice, AnalyzerDiagnostics* diagnostics) const = 0;

  // Finds the best path in the lattice.
  virtual std::vector<NodeT*> FindBestPath(const LatticeT& lattice) const = 0;

  // Enumerates the nbest results in the lattice.
  virtual std::vector<std::vector<NodeT*>> NBest(
      const LatticeT& lattice, std::size_t nbest_size) const = 0;

  // Populates the lattice and finds the best path in it.
  virtual absl::StatusOr<std::vector<NodeT*>> Analyze(
      absl::string_view sentence, LatticeT* lattice,
      AnalyzerDiagnostics* diagnostics) const {
    ABSL_RETURN_IF_ERROR(
        PrepareForFindBestPath(sentence, lattice, diagnostics));
    return FindBestPath(*lattice);
  }

  virtual absl::StatusOr<std::vector<NodeT*>> Analyze(
      const AnnotatedSentence& sentence, LatticeT* lattice,
      AnalyzerDiagnostics* diagnostics) const {
    ABSL_RETURN_IF_ERROR(
        PrepareForFindBestPath(sentence, lattice, diagnostics));
    return FindBestPath(*lattice);
  }

  virtual absl::StatusOr<std::vector<std::vector<NodeT*>>> Analyze(
      absl::string_view sentence, LatticeT* lattice, std::size_t nbest_size,
      AnalyzerDiagnostics* diagnostics) const {
    ABSL_RETURN_IF_ERROR(
        PrepareForFindBestPath(sentence, lattice, diagnostics));
    return NBest(*lattice, nbest_size);
  }

  virtual absl::StatusOr<std::vector<std::vector<NodeT*>>> Analyze(
      const AnnotatedSentence& sentence, LatticeT* lattice,
      std::size_t nbest_size, AnalyzerDiagnostics* diagnostics) const {
    ABSL_RETURN_IF_ERROR(
        PrepareForFindBestPath(sentence, lattice, diagnostics));
    return NBest(*lattice, nbest_size);
  }

  virtual absl::Status PrepareForFindBestPath(
      absl::string_view sentence, LatticeT* lattice,
      AnalyzerDiagnostics* diagnostics) const {
    return PopulateNodes(sentence, lattice, diagnostics);
  }

  virtual absl::Status PrepareForFindBestPath(
      const AnnotatedSentence& sentence, LatticeT* lattice,
      TextDictionary* unknown_tokens, AnalyzerDiagnostics* diagnostics) const {
    return PopulateNodes(sentence, lattice, unknown_tokens, diagnostics);
  }

  absl::Status PrepareForFindBestPath(
      const AnnotatedSentence& sentence, LatticeT* lattice,
      AnalyzerDiagnostics* diagnostics = nullptr) const {
    return PrepareForFindBestPath(sentence, lattice,
                                  /*unknown_tokens=*/nullptr, diagnostics);
  }

  virtual absl::Status PopulateNodes(absl::string_view sentence,
                                     LatticeT* lattice) const {
    return PopulateNodes(sentence, lattice, /*diagnostics=*/nullptr);
  }

  virtual absl::Status PopulateNodes(const AnnotatedSentence& annotation,
                                     LatticeT* lattice,
                                     TextDictionary* unknown_tokens) const {
    return PopulateNodes(annotation, lattice, unknown_tokens,
                         /*diagnostics=*/nullptr);
  }

  virtual absl::Status PopulateNodes(const AnnotatedSentence& annotation,
                                     LatticeT* lattice) const {
    return PopulateNodes(annotation, lattice, /*unknown_tokens=*/nullptr,
                         /*diagnostics=*/nullptr);
  }

  // Populates nodes to the `lattice` from the raw sentence.
  virtual absl::Status PopulateNodes(absl::string_view sentence,
                                     LatticeT* lattice,
                                     AnalyzerDiagnostics* diagnostics) const {
    ABSL_RETURN_IF_ERROR(
        lattice->SetText(sentence, /*copy_text=*/false, diagnostics));
    return PopulateNodes(lattice, diagnostics);
  }
};

}  // namespace mecari

#endif  // MECARI_BASE_ANALYZER_H_
