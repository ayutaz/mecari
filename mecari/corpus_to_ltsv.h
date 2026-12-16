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

#ifndef MECARI_CORPUS_TO_LTSV_H_
#define MECARI_CORPUS_TO_LTSV_H_

#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "mecari/corpus.pb.h"

namespace mecari {

enum LTSVOutputFlags {
  // Do not output `eos:true` for tokens that have the `eos` attribute.
  LTSV_OUTPUT_SKIP_EOS = 1,

  // Do not output lexical accents.
  LTSV_OUTPUT_SKIP_LEXICAL_ACCENTS = 1 << 1,

  // Do not output actual accents.
  LTSV_OUTPUT_SKIP_ACCENTS = 1 << 2,

  // Do not output token.summary.
  LTSV_OUTPUT_SKIP_SUMMARY = 1 << 3,

  // Do not output pos, cost, lid, and rid.
  LTSV_OUTPUT_SKIP_MECAB_ATTRIBUTES = 1 << 4,

  // Do not output accent continuation markers (>).
  LTSV_OUTPUT_NO_ACCENT_CONTINUATION_MARKERS = 1 << 5,

  // Populate spelling on pron and reading parts, e.g. じゅー_0/十.
  LTSV_OUTPUT_SPELLING = 1 << 6,

  // Output the Keihan-type fields `low_onset` (the register of the phrase) and
  // `pitch` (H/L per mora, `KeihanPitchPattern`), one value per pron part as
  // in `pron` ("-" for parts without an accent), after the other columns of
  // tokens with an accented pron part. Only for sentences: the pitch depends
  // on the whole phrase, so token-level `ToLTSV` ignores this flag.
  LTSV_OUTPUT_KEIHAN_FIELDS = 1 << 7,
};

// Flags for corpus sentence output in LTSV format.
constexpr int kLTSVCorpusSentenceFlags = LTSV_OUTPUT_SKIP_LEXICAL_ACCENTS;

// Flags for dictionary output in LTSV format.
constexpr int kLTSVDictionaryFlags = LTSV_OUTPUT_SPELLING;

// Flags for corpus sentence output in mcorpus format.
constexpr int kMCorpusSentenceFlags =
    LTSV_OUTPUT_SKIP_LEXICAL_ACCENTS |
    LTSV_OUTPUT_NO_ACCENT_CONTINUATION_MARKERS;

// Emits `token` as single-line string.
absl::Status ToLTSV(const Token& token, std::string* out, int flags = 0);
absl::StatusOr<std::string> ToLTSV(const Token& token, int flags = 0);

absl::Status ToLTSV(const AnnotatedSentence& sentence, std::string* out,
                    int flags = 0);
absl::StatusOr<std::string> ToLTSV(const AnnotatedSentence& sentence,
                                   int flags = 0);
absl::StatusOr<std::string> ToLTSV(const TrainingCorpus& corpus, int flags = 0);

// Emit pron parts in the same format as LTSV values.
absl::Status ToString(
    const google::protobuf::RepeatedPtrField<Token::PronPart>& pron_parts,
    std::string* out, int flags = 0);
absl::StatusOr<std::string> ToString(
    const google::protobuf::RepeatedPtrField<Token::PronPart>& pron_parts,
    int flags = 0);

// Emit a single pron part in the same format as LTSV values;
absl::Status ToString(const Token::PronPart& part, std::string* out,
                      int flags = 0);

}  // namespace mecari

#endif  // MECARI_CORPUS_TO_LTSV_H_
