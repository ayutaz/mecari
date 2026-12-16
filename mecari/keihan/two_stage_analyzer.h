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

// Two-stage Keihan-type analysis (design §5.2).
//
//   Stage 1: a Tokyo-type model (the public model) decides the segmentation
//            and the pronunciations.
//   Stage 2: a Keihan-type model analyzes the sentence again with stage 1's
//            segmentation and pronunciations as constraints (as
//            `mecari_analyze_main --input_format=corpus
//            --apply_markup_constraints --ignore_markup_pitch_accent` does
//            with stage 1's mcorpus output) and predicts the accents.
//
// The output always has stage 1's tokens and pronunciations. When stage 2
// fails, or its segmentation or pronunciations differ from stage 1's (e.g. its
// dictionary has the word only with another pronunciation), or its accents
// have no Keihan-type pitch pattern, the accents are instead converted from
// stage 1's Tokyo-type accents (by default with the learned converter,
// `ConvertAccentsTokyoToKeihanLearned`; `TwoStageOptions::fallback`), and
// `fell_back` is set.
//
// Without stage 2, `AnalyzeConverted` runs stage 1 only and converts its
// accents: the converter mode (the default Keihan-type analysis, E2c) or, for
// comparison, the B2 rule table (`ConvertAccentsTokyoToKeihan`).

#ifndef MECARI_KEIHAN_TWO_STAGE_ANALYZER_H_
#define MECARI_KEIHAN_TWO_STAGE_ANALYZER_H_

#include <string>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"
#include "mecari/input_normalization.h"
#include "mecari/japanese_nodes_to_sentence.h"
#include "mecari/keihan/tokyo_to_keihan_rules.h"
#include "mecari/pitch_accent/japanese_accent_label.h"

namespace mecari {

struct TwoStageResult {
  AnnotatedSentence sentence;
  // Whether the accents were converted by rule from stage 1's.
  bool fell_back = false;
  // Why it fell back ("" when it did not).
  std::string fallback_reason;
};

// How Tokyo-type accents are converted to Keihan-type ones.
enum class KeihanConversion {
  // The learned converter (`ConvertAccentsTokyoToKeihanLearned`).
  kLearnedConverter,
  // The B2 rule table (`ConvertAccentsTokyoToKeihan`), kept for comparison.
  kRules,
};

struct TwoStageOptions {
  // Whether to normalize the input text first (`NormalizeAndRewrite`), as
  // `mecari_analyze_main --normalize_input` (default true) does.
  bool normalize_input = true;
  // The conversion used when stage 2's accents cannot be kept.
  KeihanConversion fallback = KeihanConversion::kLearnedConverter;
};

// Replaces the Tokyo-type accents of `sentence` with Keihan-type ones,
// phrase by phrase (phrase boundaries and parts without an accent are kept).
//
// For each accent phrase, the "word" is the phrase-head token (all its pron
// parts in the phrase). Its mora count m and nucleus k (the phrase's first
// nucleus if it falls within the word, else 0 = heiban) give the Tokyo-type
// category (`TokyoAccentCategory`), and `ConvertTokyoToKeihan(m, category)`
// gives the register and the nucleus, placed within the word. If that label
// has no nucleus and a later part of the phrase has a Tokyo-type one (ます,
// まで, でしょう, ...), the first such nucleus is kept where it is (at mora 2
// or later of the phrase, so never L1); if the label has a nucleus, later ones
// are dropped. As `PropagateAccentRegister` does, the register is set on the
// phrase's parts up to and including the nucleus part (all of them without a
// nucleus), and false after it.
void ConvertAccentsTokyoToKeihan(AnnotatedSentence* sentence);

// Replaces the Tokyo-type accents of `sentence` with Keihan-type ones from the
// learned converter (`ConvertTokyoToKeihanLearned`), phrase by phrase, as the
// silver labeler's converter mode does (`keihan_tools.silver.label_sentence`
// after E2b fix 1, without its lexicon and its Sino-Japanese two-kanji
// exception, which need MeCab; the Python version is
// `keihan_tools.converter_cpp.cpp_label_sentence`):
//
//  - Phrases (and their boundaries) are stage 1's. In a phrase, the content
//    word is the phrase-head token and the following tokens up to (not
//    including) the first function token: a token wholly in the phrase whose
//    surface is a function word (`IsKeihanFunctionSurface`; stage 1 has no
//    part of speech).
//  - The phrase's Tokyo-type nucleus (its first one) within the content word
//    is converted with the content word: surface, reading, moras. A content
//    word of two or more tokens keeps the register of its front part (the
//    head token, converted alone), unless that would give L1.
//  - A Tokyo-type nucleus after the content word (on ます, まし, ...) keeps
//    its position; only the register comes from the content word (converted
//    without a nucleus).
//  - The register is set on the parts up to and including the nucleus part
//    (all of them without a nucleus), as `ConvertAccentsTokyoToKeihan` does.
//  - Parts without an accent (silence, sil-s) are not in any phrase: they
//    add no mora, and a token counts as wholly in a phrase when all its
//    accented parts are.
void ConvertAccentsTokyoToKeihanLearned(AnnotatedSentence* sentence);

// The label of a phrase whose Tokyo-type nucleus (mora `tokyo_nucleus` of the
// phrase) is after its content word: the nucleus keeps its position, the
// register comes from the content word's label `content`. Never L1: with a
// zero-mora content word and `tokyo_nucleus` 1, H1. (Python:
// `keihan_tools.silver.keep_tokyo_nucleus_after_content_word`.)
KeihanLabel KeepTokyoNucleusAfterContentWord(KeihanLabel content,
                                             int tokyo_nucleus);

// Sets every accent phrase of `sentence` that has no Keihan-type pitch
// pattern (`KeihanPhrasePitches`, which counts moras with `LengthInMora`: a
// low-onset phrase whose first nucleus is on its first mora) to H0: high
// onset, no nucleus. Phrase boundaries, tokens and prons are kept. Returns
// the number of phrases changed. (Python:
// `keihan_tools.converter_cpp.reset_invalid_phrases`.)
//
// The conversions count moras with `KeihanMoraCount`, which differs from
// `LengthInMora` for non-kana and isolated small kana in a pron (・あめ,
// ぃぇー); there a converted nucleus can land on the first mora of a
// low-onset phrase.
int ResetInvalidKeihanPhrases(AnnotatedSentence* sentence);

// `ConvertAccentsTokyoToKeihanLearned` or `ConvertAccentsTokyoToKeihan`,
// then `ResetInvalidKeihanPhrases`, so that every phrase has a Keihan-type
// pitch pattern.
void ConvertAccentsToKeihan(AnnotatedSentence* sentence,
                            KeihanConversion conversion);

// OK if `a` and `b` have the same tokens (surfaces) and the same pron parts
// (pronunciations), ignoring accents; otherwise FailedPrecondition saying
// where they differ.
absl::Status CheckSameSegmentationAndProns(const AnnotatedSentence& a,
                                           const AnnotatedSentence& b);

// The stage 2 input made from stage 1's output: `stage1` written as mcorpus
// and parsed back (as the 2-stage spike did through files), accents removed,
// and token surfaces normalized when `normalize` (as the input text was; see
// `TwoStageOptions::normalize_input`).
absl::StatusOr<AnnotatedSentence> MakeStage2Input(
    const AnnotatedSentence& stage1, bool normalize);

// Combines the outputs of the two stages (see the file comment). `stage1` has
// Tokyo-type accents; `stage2` is stage 2's output or its error. `fallback`
// converts stage 1's accents when stage 2's cannot be kept.
TwoStageResult MergeTwoStage(
    const AnnotatedSentence& stage1,
    const absl::StatusOr<AnnotatedSentence>& stage2,
    KeihanConversion fallback = KeihanConversion::kLearnedConverter);

// Whether `AnalyzerT` is a pitch-accent analyzer (has an accent model).
template <typename AnalyzerT>
concept PitchAccentAnalyzer = requires(const AnalyzerT& analyzer) {
  analyzer.accent_feature_extractor();
};

// OK if `stage1` is a Tokyo-type pitch-accent model; otherwise
// InvalidArgument whose message starts with `what`.
template <typename Stage1T>
absl::Status ValidateStage1Model(const Stage1T& stage1,
                                 absl::string_view what) {
  if constexpr (!PitchAccentAnalyzer<Stage1T>) {
    return absl::InvalidArgumentError(
        absl::StrCat(what,
                     ": stage 1 must be a Tokyo-type pitch-accent model "
                     "(this model has no accents)"));
  } else {
    if (stage1.accent_feature_extractor() == nullptr ||
        stage1.accent_feature_extractor()->accent_system() !=
            AccentSystem::kTokyo) {
      return absl::InvalidArgumentError(absl::StrCat(
          what, ": stage 1 must be a Tokyo-type pitch-accent model"));
    }
    return absl::OkStatus();
  }
}

// OK if `stage1` is a Tokyo-type and `stage2` a Keihan-type pitch-accent
// model; otherwise InvalidArgument.
template <typename Stage1T, typename Stage2T>
absl::Status ValidateTwoStageModels(const Stage1T& stage1,
                                    const Stage2T& stage2) {
  if constexpr (!PitchAccentAnalyzer<Stage1T> ||
                !PitchAccentAnalyzer<Stage2T>) {
    return absl::InvalidArgumentError(
        "Two-stage analysis needs pitch-accent models for both stages");
  } else {
    ABSL_RETURN_IF_ERROR(ValidateStage1Model(stage1, "Two-stage analysis"));
    if (stage2.accent_feature_extractor() == nullptr ||
        stage2.accent_feature_extractor()->accent_system() !=
            AccentSystem::kKeihan) {
      return absl::InvalidArgumentError(
          "Two-stage analysis: stage 2 must be a Keihan-type pitch-accent "
          "model");
    }
    return absl::OkStatus();
  }
}

// Stage 1 alone: `text` (normalized first when `normalize`) analyzed by
// `stage1` with its (Tokyo-type) accents, as `mecari_analyze_main` does.
template <typename Stage1T>
  requires PitchAccentAnalyzer<Stage1T>
absl::StatusOr<AnnotatedSentence> AnalyzeStage1(const Stage1T& stage1,
                                                absl::string_view text,
                                                bool normalize) {
  std::string line(text);
  if (normalize) {
    ABSL_ASSIGN_OR_RETURN(line, NormalizeAndRewrite(line));
  }
  AnnotatedSentence first;
  typename Stage1T::lattice_type lattice;
  ABSL_ASSIGN_OR_RETURN(
      const auto nodes,
      stage1.Analyze(line, &lattice, /*diagnostics=*/nullptr));
  ABSL_RETURN_IF_ERROR(
      stage1.PredictAccents(&lattice, nodes, /*diagnostics=*/nullptr));
  ABSL_RETURN_IF_ERROR(PopulateAnalyzerResult(lattice.text(), nodes, &first));
  return first;
}

// Keihan-type analysis without stage 2: analyzes `text` with `stage1` (a
// Tokyo-type pitch-accent model) and converts its accents (`conversion`; the
// learned converter is the converter mode). `options.fallback` is not used.
template <typename Stage1T>
absl::StatusOr<AnnotatedSentence> AnalyzeConverted(
    const Stage1T& stage1, absl::string_view text, KeihanConversion conversion,
    const TwoStageOptions& options = {}) {
  ABSL_RETURN_IF_ERROR(ValidateStage1Model(stage1, "Keihan conversion"));
  if constexpr (PitchAccentAnalyzer<Stage1T>) {
    ABSL_ASSIGN_OR_RETURN(AnnotatedSentence sentence,
                          AnalyzeStage1(stage1, text, options.normalize_input));
    ConvertAccentsToKeihan(&sentence, conversion);
    return sentence;
  } else {
    // Not reached: `ValidateStage1Model` rejects these analyzers.
    return absl::InternalError("Keihan conversion: unsupported analyzer");
  }
}

// Stage 2 of `AnalyzeTwoStage` on `first`, stage 1's result (`AnalyzeStage1`
// with the same `options.normalize_input`), for callers that already have it.
// `stage2` must be a Keihan-type pitch-accent model (`ValidateTwoStageModels`).
template <typename Stage2T>
  requires PitchAccentAnalyzer<Stage2T>
TwoStageResult AnalyzeStage2(const AnnotatedSentence& first,
                             const Stage2T& stage2,
                             const TwoStageOptions& options = {}) {
  const auto run_stage2 = [&]() -> absl::StatusOr<AnnotatedSentence> {
    ABSL_ASSIGN_OR_RETURN(const AnnotatedSentence input,
                          MakeStage2Input(first, options.normalize_input));
    typename Stage2T::lattice_type lattice;
    ABSL_ASSIGN_OR_RETURN(
        const auto nodes,
        stage2.Analyze(input, &lattice, /*diagnostics=*/nullptr));
    ABSL_RETURN_IF_ERROR(
        stage2.PredictAccents(&lattice, nodes, /*diagnostics=*/nullptr));
    AnnotatedSentence second;
    ABSL_RETURN_IF_ERROR(
        PopulateAnalyzerResult(lattice.text(), nodes, &second));
    return second;
  };
  return MergeTwoStage(first, run_stage2(), options.fallback);
}

// Analyzes `text` with `stage1` (a Tokyo-type pitch-accent model) and then
// `stage2` (a Keihan-type pitch-accent model). Errors of stage 1 are returned;
// errors of stage 2 make it fall back (`options.fallback`).
template <typename Stage1T, typename Stage2T>
absl::StatusOr<TwoStageResult> AnalyzeTwoStage(
    const Stage1T& stage1, const Stage2T& stage2, absl::string_view text,
    const TwoStageOptions& options = {}) {
  ABSL_RETURN_IF_ERROR(ValidateTwoStageModels(stage1, stage2));
  if constexpr (PitchAccentAnalyzer<Stage1T> && PitchAccentAnalyzer<Stage2T>) {
    ABSL_ASSIGN_OR_RETURN(const AnnotatedSentence first,
                          AnalyzeStage1(stage1, text, options.normalize_input));
    return AnalyzeStage2(first, stage2, options);
  } else {
    // Not reached: `ValidateTwoStageModels` rejects these analyzers.
    return absl::InternalError("Two-stage analysis: unsupported analyzers");
  }
}

}  // namespace mecari

#endif  // MECARI_KEIHAN_TWO_STAGE_ANALYZER_H_
