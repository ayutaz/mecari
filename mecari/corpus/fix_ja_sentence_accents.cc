// Copyright 2026 Google LLC.
// Modified 2026 by The Mecari Keihan fork contributors.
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

#include "mecari/corpus/fix_ja_sentence_accents.h"

#include <cstddef>
#include <string>
#include <vector>

#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/strings/match.h"
#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"
#include "mecari/corpus_to_ltsv.h"
#include "mecari/detokenizer.h"
#include "mecari/japanese_moras.h"
#include "mecari/special_prons.h"

namespace mecari {

void FixOutOfBoundsAccents(AnnotatedSentence* sentence) {
  for (auto& token : *sentence->mutable_tokens()) {
    for (auto& part : *token.mutable_pron_parts()) {
      // Fix out-of-bounds accent.
      if (!part.has_accent() || part.accent().type() == 0) continue;
      const std::size_t num_moras = LengthInMora(part.pron());
      if (part.accent().type() <= num_moras) continue;
      LOG(ERROR) << "Invalid accent type " << part.accent().type()
                 << " for a pron with " << num_moras << " moras ["
                 << part.pron() << "] in sentence:\n"
                 << Detokenize(*sentence);
      part.mutable_accent()->set_type(num_moras);
    }
  }
}

namespace {

bool ShiftAccentLeft(Token::PronPart* prev_part, Token::PronPart* part) {
  if (part->accent().type() != 0) {
    // If the accent type is 1, we may be able to shift it to the previous
    // pron part.
    if (part->accent().type() == 1 && !part->accent().begin_group() &&
        prev_part != nullptr && prev_part->has_accent() &&
        prev_part->accent().type() == 0) {
      prev_part->mutable_accent()->set_type(LengthInMora(prev_part->pron()));
    }
    part->mutable_accent()->set_type(part->accent().type() - 1);
    return true;
  } else if (!part->accent().begin_group() && prev_part != nullptr &&
             prev_part->has_accent()) {
    prev_part->mutable_accent()->set_type(prev_part->accent().type());
    return true;
  }
  return false;
}

std::string DebugAccentsString(const Token::PronPart* prev_part,
                               const Token::PronPart* part) {
  std::string result;
  if (prev_part != nullptr && prev_part->has_accent()) {
    CHECK_OK(ToString(*prev_part, &result, kMCorpusSentenceFlags));
    result += ' ';
  }
  CHECK_OK(ToString(*part, &result, kMCorpusSentenceFlags));
  return result;
}

}  // namespace

void FixAccentsOnInvalidMora(AnnotatedSentence* sentence,
                             AccentSystem accent_system) {
  // Keihan-type accents may put the down-pitch on ん, ー and っ.
  if (accent_system == AccentSystem::kKeihan) return;
  const auto maybe_fix_part = [sentence](Token::PronPart* prev_part,
                                         Token::PronPart* part) -> bool {
    if (!part->has_accent() || part->accent().type() == 0) return false;
    const std::vector<absl::string_view> moras = SplitIntoMoras(part->pron());
    const absl::string_view mora = moras[part->accent().type() - 1];
    if (mora != "ん" && mora != "ー" && mora != "っ") return false;
    const std::string before = DebugAccentsString(prev_part, part);
    if (ShiftAccentLeft(prev_part, part)) {
      const std::string after = DebugAccentsString(prev_part, part);
      LOG(WARNING) << "Adjusted invalid down-pitch on " << mora << " ["
                   << before << " -> " << after << "] in sentence:\n"
                   << Detokenize(*sentence);
      return true;
    }
    return false;
  };

  Token::PronPart* prev_non_empty_part = nullptr;
  bool modified;
  do {
    modified = false;
    for (auto& token : *sentence->mutable_tokens()) {
      for (auto& part : *token.mutable_pron_parts()) {
        if (maybe_fix_part(prev_non_empty_part, &part)) modified = true;
        if (part.pron() != kEmptyPron) prev_non_empty_part = &part;
      }
    }
  } while (modified);
}

// Ensures begin_group after silences and no accent on special prons.
// Also detects and fixes out-of-bounds accents types.
void FixupAccents(AnnotatedSentence* sentence) {
  Token::PronPart* prev_non_empty_part = nullptr;
  for (auto& token : *sentence->mutable_tokens()) {
    for (auto& part : *token.mutable_pron_parts()) {
      // Ensure sils and unks have no accent.
      // Ensure begin group after sil.
      if (absl::StartsWith(part.pron(), kAnySil) || part.pron() == kUnkPron) {
        part.clear_accent();
      } else if (part.has_accent() &&
                 (prev_non_empty_part == nullptr ||
                  absl::StartsWith(prev_non_empty_part->pron(), kAnySil))) {
        auto& accent = *part.mutable_accent();
        accent.set_begin_group(true);
        // A Keihan-type continuation keeps the register propagated to it: up
        // to the down-pitch of a low-onset phrase its pitch is low, so after
        // the sil it starts a low-onset phrase. The exception is a down-pitch
        // on its first mora, an L1 that no label represents; it starts a
        // high-onset phrase instead.
        if (accent.low_onset() && accent.type() == 1) {
          accent.set_low_onset(false);
        }
      }
      if (part.pron() != kEmptyPron) prev_non_empty_part = &part;
    }
  }
  FixOutOfBoundsAccents(sentence);
}

}  // namespace mecari
