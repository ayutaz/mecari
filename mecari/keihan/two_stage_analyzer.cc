// Copyright 2026 The Mecari Keihan fork contributors.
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

#include "mecari/keihan/two_stage_analyzer.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/corpus.pb.h"
#include "mecari/input_normalization.h"
#include "mecari/japanese_mcorpus_format.h"
#include "mecari/japanese_moras.h"
#include "mecari/keihan/pitch_pattern.h"
#include "mecari/keihan/tokyo_to_keihan_converter.h"
#include "mecari/keihan/tokyo_to_keihan_rules.h"

namespace mecari {
namespace {

int MoraCount(const Token::PronPart& part) {
  return static_cast<int>(LengthInMora(part.pron()));
}

// A pron part with an accent and the index of its token.
struct AccentedPart {
  Token::PronPart* part;
  int token;
};

// The pron parts of `sentence` that have an accent, in order.
std::vector<AccentedPart> AccentedParts(AnnotatedSentence* sentence) {
  std::vector<AccentedPart> parts;
  for (int i = 0; i < sentence->tokens_size(); ++i) {
    for (Token::PronPart& part :
         *sentence->mutable_tokens(i)->mutable_pron_parts()) {
      if (part.has_accent()) parts.push_back({&part, i});
    }
  }
  return parts;
}

// Converts one accent phrase, `parts` (all accented, the first one opening
// the phrase). See `ConvertAccentsTokyoToKeihan`.
void ConvertPhrase(absl::Span<const AccentedPart> parts) {
  // The word: the parts of the phrase-head token. Its Tokyo-type nucleus is
  // the phrase's first nucleus if that falls within the word (else heiban).
  // The first nucleus after the word (ます, です, ...) is kept separately.
  size_t word_end = 0;  // exclusive
  int word_moras = 0;
  int tokyo_nucleus = 0;  // within the word
  int later_nucleus = 0;  // in the phrase, after the word
  {
    int moras = 0;
    for (size_t i = 0; i < parts.size(); ++i) {
      const bool in_word = parts[i].token == parts[0].token;
      if (in_word) word_end = i + 1;
      const int part_moras = MoraCount(*parts[i].part);
      const int type = static_cast<int>(parts[i].part->accent().type());
      if (type > 0) {
        const int nucleus = moras + std::min(type, part_moras);
        if (in_word) {
          if (tokyo_nucleus == 0) tokyo_nucleus = nucleus;
        } else if (later_nucleus == 0) {
          later_nucleus = nucleus;
        }
      }
      moras += part_moras;
    }
    for (size_t i = 0; i < word_end; ++i) {
      word_moras += MoraCount(*parts[i].part);
    }
  }
  const KeihanLabel label = ConvertTokyoToKeihan(
      word_moras, TokyoAccentCategory(word_moras, tokyo_nucleus));
  // The word's nucleus wins; without one, a later nucleus stays where it is
  // (at mora 2 or later of the phrase, so never L1).
  const int keihan_nucleus =
      label.type > 0 ? std::min(label.type, word_moras) : later_nucleus;

  // Places the nucleus and the register (up to and including the nucleus
  // part; the whole phrase without a nucleus).
  bool low_onset = label.low_onset;
  int moras = 0;
  for (const AccentedPart& accented : parts) {
    Token::PronPart* const part = accented.part;
    Token::PronPart::Accent& accent = *part->mutable_accent();
    const int part_moras = MoraCount(*part);
    accent.set_type(0);
    accent.set_low_onset(low_onset);
    if (keihan_nucleus > moras && keihan_nucleus <= moras + part_moras) {
      accent.set_type(keihan_nucleus - moras);
      low_onset = false;
    }
    moras += part_moras;
  }
}

// Converts one accent phrase with the learned converter. See
// `ConvertAccentsTokyoToKeihanLearned` (and its Python version,
// `keihan_tools.silver.label_sentence` / `_converter_label` / `_span_label`).
void ConvertPhraseLearned(const AnnotatedSentence& sentence,
                          absl::Span<const AccentedPart> parts) {
  // The phrase's moras and its first Tokyo-type nucleus (from its start), as
  // the converter counts moras.
  int phrase_moras = 0;
  int tokyo_nucleus = 0;
  // The tokens of the phrase in order, with their parts in the phrase.
  struct PhraseToken {
    int token;
    int parts = 0;
    std::string reading;
    int moras = 0;
  };
  std::vector<PhraseToken> tokens;
  for (const AccentedPart& accented : parts) {
    const Token::PronPart& part = *accented.part;
    const int part_moras = KeihanMoraCount(part.pron());
    const int type = static_cast<int>(part.accent().type());
    if (type > 0 && tokyo_nucleus == 0) {
      // `type` counts moras as `LengthInMora` does, `part_moras` as
      // `KeihanMoraCount` does. This assumes that the two agree up to the
      // nucleus within a part (the converter's data and the Python labeler
      // count the same way); `std::min` keeps the nucleus within the part
      // when they do not. `keihan_tools.silver.label_sentence` makes the same
      // assumption.
      tokyo_nucleus = phrase_moras + std::min(type, part_moras);
    }
    phrase_moras += part_moras;
    if (tokens.empty() || tokens.back().token != accented.token) {
      tokens.push_back({.token = accented.token});
    }
    ++tokens.back().parts;
    tokens.back().reading += part.pron();
    tokens.back().moras += part_moras;
  }
  if (tokens.empty()) return;

  // The content word: the head token and the following tokens up to the first
  // function token (one wholly in the phrase: all its accented parts, so a
  // trailing silence part does not count).
  size_t span_end = 1;
  for (; span_end < tokens.size(); ++span_end) {
    const Token& token = sentence.tokens(tokens[span_end].token);
    const int accented_parts = static_cast<int>(
        absl::c_count_if(token.pron_parts(), [](const Token::PronPart &part) {
          return part.has_accent();
        }));
    if (tokens[span_end].parts == accented_parts &&
        IsKeihanFunctionSurface(token.surface())) {
      break;
    }
  }
  // The converter on the first `n` tokens of the phrase.
  const auto convert = [&](size_t n, int moras, int nucleus) {
    std::string surface;
    std::string reading;
    for (size_t i = 0; i < n; ++i) {
      surface += sentence.tokens(tokens[i].token).surface();
      reading += tokens[i].reading;
    }
    return ConvertTokyoToKeihanLearned({surface, reading, moras, nucleus});
  };
  int span_moras = 0;
  for (size_t i = 0; i < span_end; ++i) span_moras += tokens[i].moras;
  // The content word's label; with two or more tokens, the register of its
  // front part (the head token) unless that gives L1.
  const auto span_label = [&](int nucleus) {
    const KeihanLabel whole = convert(span_end, span_moras, nucleus);
    if (span_end < 2) return whole;
    const int front_moras = tokens[0].moras;
    const KeihanLabel front = convert(
        1, front_moras, 0 < nucleus && nucleus <= front_moras ? nucleus : 0);
    const KeihanLabel label{front.low_onset, whole.type};
    return label.low_onset && label.type == 1 ? whole : label;
  };
  KeihanLabel label;
  if (tokyo_nucleus > span_moras) {
    // The Tokyo-type nucleus is after the content word: it keeps its
    // position, and the register comes from the content word.
    label = KeepTokyoNucleusAfterContentWord(span_label(0), tokyo_nucleus);
  } else {
    label = span_label(tokyo_nucleus);
  }
  const int nucleus = std::min(label.type, phrase_moras);

  bool low_onset = label.low_onset;
  int moras = 0;
  for (const AccentedPart& accented : parts) {
    Token::PronPart::Accent& accent = *accented.part->mutable_accent();
    const int part_moras = KeihanMoraCount(accented.part->pron());
    accent.set_type(0);
    accent.set_low_onset(low_onset);
    if (nucleus > moras && nucleus <= moras + part_moras) {
      accent.set_type(nucleus - moras);
      low_onset = false;
    }
    moras += part_moras;
  }
}

std::vector<KeihanPitchPart> PitchParts(const AnnotatedSentence& sentence) {
  std::vector<KeihanPitchPart> parts;
  for (const Token& token : sentence.tokens()) {
    for (const Token::PronPart& part : token.pron_parts()) {
      parts.push_back({.mora_count = MoraCount(part),
                       .has_accent = part.has_accent(),
                       .phrase_start = part.accent().begin_group(),
                       .low_onset = part.accent().low_onset(),
                       .type = static_cast<int>(part.accent().type())});
    }
  }
  return parts;
}

std::string TokenDebugString(const Token& token) {
  std::vector<absl::string_view> prons;
  for (const Token::PronPart& part : token.pron_parts()) {
    prons.push_back(part.pron());
  }
  return absl::StrCat(token.surface(), "(", absl::StrJoin(prons, " "), ")");
}

TwoStageResult FallBack(const AnnotatedSentence& stage1, std::string reason,
                        KeihanConversion conversion) {
  TwoStageResult result{.sentence = stage1,
                        .fell_back = true,
                        .fallback_reason = std::move(reason)};
  ConvertAccentsToKeihan(&result.sentence, conversion);
  return result;
}

}  // namespace

KeihanLabel KeepTokyoNucleusAfterContentWord(KeihanLabel content,
                                             int tokyo_nucleus) {
  // With a zero-mora content word the nucleus can be at mora 1; a low onset
  // there would be L1, which is not a Keihan-type pattern.
  return {content.low_onset && tokyo_nucleus != 1, tokyo_nucleus};
}

void ConvertAccentsTokyoToKeihan(AnnotatedSentence* sentence) {
  const std::vector<AccentedPart> parts = AccentedParts(sentence);
  const absl::Span<const AccentedPart> all(parts);
  size_t begin = 0;
  for (size_t i = 1; i <= parts.size(); ++i) {
    if (i == parts.size() || parts[i].part->accent().begin_group()) {
      ConvertPhrase(all.subspan(begin, i - begin));
      begin = i;
    }
  }
}

absl::Status CheckSameSegmentationAndProns(const AnnotatedSentence& a,
                                           const AnnotatedSentence& b) {
  const int n = std::min(a.tokens_size(), b.tokens_size());
  for (int i = 0; i < n; ++i) {
    const Token& ta = a.tokens(i);
    const Token& tb = b.tokens(i);
    bool same = ta.surface() == tb.surface() &&
                ta.pron_parts_size() == tb.pron_parts_size();
    for (int j = 0; same && j < ta.pron_parts_size(); ++j) {
      same = ta.pron_parts(j).pron() == tb.pron_parts(j).pron();
    }
    if (!same) {
      return absl::FailedPreconditionError(
          absl::StrCat("token ", i, ": ", TokenDebugString(ta), " vs ",
                       TokenDebugString(tb)));
    }
  }
  if (a.tokens_size() != b.tokens_size()) {
    return absl::FailedPreconditionError(absl::StrCat(
        "token count: ", a.tokens_size(), " vs ", b.tokens_size()));
  }
  return absl::OkStatus();
}

absl::StatusOr<AnnotatedSentence> MakeStage2Input(
    const AnnotatedSentence& stage1, bool normalize) {
  ABSL_ASSIGN_OR_RETURN(std::string line, SerializeMcorpusLine(stage1));
  while (!line.empty() && line.back() == '\n') line.pop_back();
  AnnotatedSentence input;
  ABSL_RETURN_IF_ERROR(ParseMcorpusSentence(line, &input));
  // As `mecari_analyze_main --apply_markup_constraints
  // --ignore_markup_pitch_accent` does with its input. Surfaces are left as
  // they are when the input text was not normalized, so that they still match
  // stage 1's.
  for (Token& token : *input.mutable_tokens()) {
    if (normalize) {
      ABSL_ASSIGN_OR_RETURN(*token.mutable_surface(),
                            NormalizeAndRewrite(token.surface()));
    }
    for (Token::PronPart& part : *token.mutable_pron_parts()) {
      part.clear_accent();
    }
  }
  return input;
}

void ConvertAccentsTokyoToKeihanLearned(AnnotatedSentence* sentence) {
  const std::vector<AccentedPart> parts = AccentedParts(sentence);
  const absl::Span<const AccentedPart> all(parts);
  size_t begin = 0;
  for (size_t i = 1; i <= parts.size(); ++i) {
    if (i == parts.size() || parts[i].part->accent().begin_group()) {
      ConvertPhraseLearned(*sentence, all.subspan(begin, i - begin));
      begin = i;
    }
  }
}

int ResetInvalidKeihanPhrases(AnnotatedSentence* sentence) {
  const std::vector<AccentedPart> parts = AccentedParts(sentence);
  int reset = 0;
  // Checks the phrase `parts[begin, end)` as `KeihanPhrasePitches` and the
  // writers (`SerializeMcorpusLine`, `ToLTSV`) do, and sets it to H0 if it
  // fails.
  const auto check_phrase = [&](size_t begin, size_t end) {
    int length = 0;
    int nucleus = 0;
    bool writable = true;
    for (size_t i = begin; i < end; ++i) {
      const Token::PronPart& part = *parts[i].part;
      const int moras = MoraCount(part);
      const int type = static_cast<int>(part.accent().type());
      if (type < 0 || type > moras) writable = false;
      if (type != 0 && nucleus == 0) nucleus = length + type;
      length += moras;
    }
    const bool low_onset = parts[begin].part->accent().low_onset();
    if (writable && KeihanPitchPattern(length, low_onset, nucleus).size() ==
                        static_cast<size_t>(length)) {
      return;
    }
    for (size_t i = begin; i < end; ++i) {
      Token::PronPart::Accent& accent = *parts[i].part->mutable_accent();
      accent.set_low_onset(false);
      accent.set_type(0);
    }
    ++reset;
  };
  size_t begin = 0;
  for (size_t i = 1; i <= parts.size(); ++i) {
    if (i == parts.size() || parts[i].part->accent().begin_group()) {
      check_phrase(begin, i);
      begin = i;
    }
  }
  return reset;
}

void ConvertAccentsToKeihan(AnnotatedSentence* sentence,
                            KeihanConversion conversion) {
  switch (conversion) {
    case KeihanConversion::kLearnedConverter:
      ConvertAccentsTokyoToKeihanLearned(sentence);
      break;
    case KeihanConversion::kRules:
      ConvertAccentsTokyoToKeihan(sentence);
      break;
  }
  ResetInvalidKeihanPhrases(sentence);
}

TwoStageResult MergeTwoStage(const AnnotatedSentence& stage1,
                             const absl::StatusOr<AnnotatedSentence>& stage2,
                             KeihanConversion fallback) {
  if (!stage2.ok()) {
    return FallBack(
        stage1, absl::StrCat("stage 2 failed: ", stage2.status().ToString()),
        fallback);
  }
  if (absl::Status same = CheckSameSegmentationAndProns(stage1, *stage2);
      !same.ok()) {
    return FallBack(
        stage1, absl::StrCat("stage 2 differs from stage 1: ", same.message()),
        fallback);
  }
  if (absl::Status pitch = KeihanPhrasePitches(PitchParts(*stage2)).status();
      !pitch.ok()) {
    return FallBack(stage1, absl::StrCat("stage 2 accents: ", pitch.message()),
                    fallback);
  }
  // Stage 1's tokens with stage 2's accents.
  TwoStageResult result{.sentence = stage1};
  for (int i = 0; i < stage1.tokens_size(); ++i) {
    Token& token = *result.sentence.mutable_tokens(i);
    for (int j = 0; j < token.pron_parts_size(); ++j) {
      const Token::PronPart& from = stage2->tokens(i).pron_parts(j);
      Token::PronPart& to = *token.mutable_pron_parts(j);
      if (from.has_accent()) {
        *to.mutable_accent() = from.accent();
      } else {
        to.clear_accent();
      }
    }
  }
  // Stage 2's phrases passed `KeihanPhrasePitches`; this also keeps a nucleus
  // beyond its part from reaching the writers.
  ResetInvalidKeihanPhrases(&result.sentence);
  return result;
}

}  // namespace mecari
