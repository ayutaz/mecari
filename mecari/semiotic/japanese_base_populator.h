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

#ifndef MECARI_SEMIOTIC_JAPANESE_BASE_POPULATOR_H_
#define MECARI_SEMIOTIC_JAPANESE_BASE_POPULATOR_H_

#include <cstddef>

#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/statusor.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/japanese_text_analysis.h"
#include "mecari/pron_type.h"
#include "mecari/semiotic/japanese_semiotic_populator.h"
#include "mecari/text.h"
#include "subako_nlp/text_matchers/text_matchers.h"

namespace mecari {

class BasePopulator {
 public:
  explicit BasePopulator(SemioticPopulator* populator)
      : populator_(populator),
        pron_type_(populator->pron_type()),
        text_(populator_->text()),
        len_(text_.size()),
        text_analysis_(populator->text_analysis()) {}

 protected:
  const Text& text() const { return text_; }

  PronType pron_type() const { return pron_type_; }

  template <typename Matcher>
  subako_nlp::text_matchers::MatchResult FindMatchBefore(
      int pos, const Matcher& matcher) const {
    return subako_nlp::text_matchers::MatchBefore(text_, pos, matcher);
  }

  template <typename Matcher>
  bool MatchBefore(int pos, const Matcher& matcher) const {
    return FindMatchBefore(pos, matcher).ok();
  }

  template <typename Matcher>
  subako_nlp::text_matchers::MatchResult FindMatchFrom(
      int pos, const Matcher& matcher) const {
    return subako_nlp::text_matchers::MatchFrom(text_, pos, matcher);
  }

  template <typename Matcher>
  bool MatchFrom(int pos, const Matcher& matcher) const {
    return subako_nlp::text_matchers::MatchFrom(text_, pos, matcher).ok();
  }

  template <typename Matcher>
  subako_nlp::text_matchers::MatchResult FindMatchAfter(
      int pos, const Matcher& matcher) const {
    return subako_nlp::text_matchers::MatchAfter(text_, pos, matcher);
  }

  template <typename Matcher>
  bool MatchAfter(int pos, const Matcher& matcher) const {
    return subako_nlp::text_matchers::MatchAfter(text_, pos, matcher).ok();
  }

  void AddOrUpdate(JapaneseSemioticType type, Span span,
                   absl::Span<const PronAndLexAccent> parts) {
    populator_->AddOrUpdate(type, span, parts);
  }

  template <typename Verbalization>
  absl::Status AddOrUpdate(JapaneseSemioticType type, Span span,
                           const absl::StatusOr<Verbalization>& verbalization,
                           absl::SourceLocation location) {
    if (!verbalization.ok()) {
      return absl::StatusBuilder(verbalization.status(), location)
             << " in span " << text_.utf8_slice(span.begin, span.end)
             << " (called from " << location.file_name() << ":"
             << location.line() << ")";
    }
    AddOrUpdate(type, span, verbalization.value());
    return absl::OkStatus();
  }

  // Whether the character at index is Unicode whitespace.
  bool is_whitespace(int index) const {
    return text_analysis_.char_categories.is_whitespace(index);
  }

  // Returns the character category at `index`.
  char character_category(int index) const {
    return text_analysis_.char_categories[index];
  }

  // Returns the index of the last preceding space,
  // or pos if there are none.
  int FindLastPrecedingSpace(int pos) const {
    return text_analysis_.char_categories.FindLastPrecedingSpace(pos);
  }

 protected:
  SemioticPopulator* populator_;
  const PronType pron_type_;
  const mecari::Text& text_;
  const std::size_t len_;
  const JapaneseTextAnalysis& text_analysis_;
};

template <typename LatticeT>
class BaseLatticePopulator : public BasePopulator {
 public:
  explicit BaseLatticePopulator(
      SemioticLatticePopulator<LatticeT>* semiotic_lattice_populator)
      : BasePopulator(semiotic_lattice_populator),
        lattice_(*semiotic_lattice_populator->mutable_lattice()) {}

 protected:
  using NodeT = typename LatticeT::value_type;

  SemioticLatticePopulator<LatticeT>* populator() {
    return static_cast<SemioticLatticePopulator<LatticeT>*>(populator_);
  }

  void MarkForDeletion(NodeT* node) { populator()->MarkForDeletion(node); }

  LatticeT& lattice_;
};

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_JAPANESE_BASE_POPULATOR_H_
