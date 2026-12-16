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

#ifndef MECARI_PITCH_ACCENT_JAPANESE_PITCH_ACCENT_ANNOTATION_PARSER_H_
#define MECARI_PITCH_ACCENT_JAPANESE_PITCH_ACCENT_ANNOTATION_PARSER_H_

#include "absl/algorithm/container.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/strings/match.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "google/protobuf/repeated_field.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "mecari/corpus.pb.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/pitch_accent/japanese_accent_label.h"

namespace mecari {

// Parses a pronunciation part with dictionary accents.
//
// Lexical accent types may be specified at the end of the pron.
// They are indicated by  an underscore (_) followed by a comma-separated
// list of integers indicating lexical accent mora indices.
// Example input: わり_0 ばし_1,2
//
// Does not validate the accents.
absl::Status ParsePronPartWithLexicalAccents(absl::string_view pron_part_str,
                                             PronAndLexAccents* out_part);

// Parses a pronunciation with dictionary accents.
//
// Pronunciation may contain multiple parts separated by spaces.
absl::Status ParsePronWithLexicalAccents(
    absl::string_view input,
    google::protobuf::RepeatedPtrField<Token::PronPart>* pron_parts);

// Same as above, but output to any STL-like container of
// `PronAndPartAndLexAccents`.
template <typename C>
absl::Status ParsePronWithLexicalAccents(absl::string_view input,
                                         C* pron_parts) {
  if (input.empty()) return absl::OkStatus();
  if (absl::StrContains(input, '!'))
    return absl::InvalidArgumentError("Unexpected ! in lexicon pron");
  if (absl::StrContains(input, '^'))
    return absl::InvalidArgumentError("Unexpected ^ in lexicon pron");
  pron_parts->reserve(pron_parts->size() + absl::c_count(input, ' ') + 1);
  for (absl::string_view pron_part_str :
       absl::StrSplit(input, ' ', absl::SkipEmpty())) {
    pron_parts->emplace_back();
    ABSL_RETURN_IF_ERROR(
        ParsePronPartWithLexicalAccents(pron_part_str, &pron_parts->back()));
  }
  return absl::OkStatus();
}

// Parses a pronunciation with subscript-style inline accents.
//
// Pronunciation may contain multiple parts separated by spaces.
//
// Each part consists of the pron, pitch accent information, and optional
// lexical accent types. Pitch accent phrase start is indicated by a leading
// "^". The down pitch position is indicated by "!" after the accent position.
//
// Does not create the accent field on a part if it has the flat non-start
// accent. Call `PopulateFlatAccentsInPronParts` if this is needed.
//
// Example input: ^さ!ん てん ^ごー はち
absl::Status ParsePronWithInlineAccents(
    absl::string_view input,
    google::protobuf::RepeatedPtrField<Token::PronPart>* pron_parts);

// Checks that there is at most one down-pitch mora (!) between each pair of
// phrase starts (^).
absl::Status ValidateSingleDownPitchPerAccentPhrase(
    const google::protobuf::RepeatedPtrField<Token::PronPart>& pron_parts);

// Checks that the down-pitch (!) is not placed on ん, ー, or っ (Tokyo-type).
// Keihan-type accents may put the down-pitch on these moras.
absl::Status ValidateDownPitchMoras(
    const google::protobuf::RepeatedPtrField<Token::PronPart>& pron_parts,
    AccentSystem accent_system = AccentSystem::kTokyo);

// Validates that lexical accents are in-bounds
absl::Status ValidateLexicalAccentBounds(const PronAndLexAccents& part);

}  // namespace mecari

#endif  // MECARI_PITCH_ACCENT_JAPANESE_PITCH_ACCENT_ANNOTATION_PARSER_H_
