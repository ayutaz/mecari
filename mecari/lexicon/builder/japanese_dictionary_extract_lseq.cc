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

#include "mecari/lexicon/builder/japanese_dictionary_extract_lseq.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/string_view.h"
#include "gloop/strings/numbers.h"
#include "gloop/util/gtl/comparator.h"
#include "mecari/corpus.pb.h"
#include "mecari/corpus_to_ltsv.h"
#include "mecari/japanese_lattice_populator.h"
#include "mecari/japanese_moras.h"
#include "mecari/japanese_pron_and_lex_accent.h"
#include "mecari/lexicon/builder/japanese_lexicon_normalizer.h"
#include "mecari/proto_util.h"
#include "mecari/semiotic/japanese_ascii_verbalization.h"
#include "mecari/text.h"

namespace mecari {

namespace {

std::string ToLseq(absl::string_view surface) {
  std::string out;
  for (const char c : surface) {
    auto verbalization = VerbalizeAsciiLetter(c).value();
    out.append(verbalization.pron);
  }
  return out;
}

std::string ConcatTokenProns(const Token& token) {
  std::size_t len = 0;
  for (const auto& part : token.pron_parts()) len += part.pron().size();
  std::string result;
  result.reserve(len);
  for (const auto& part : token.pron_parts()) result.append(part.pron());
  return result;
}

struct LseqTokenIndices {
  std::vector<size_t> ambiguous_lseq_indices;
  std::vector<size_t> unambiguous_lseq_indices;
};

LseqTokenIndices GetLseqTokenIndices(const TextDictionary& dictionary) {
  absl::flat_hash_set<std::string> ambiguous_surfaces;
  absl::flat_hash_map<absl::string_view, std::vector<size_t>> surface_to_token;
  Text text;
  const auto is_single_unknown_node = [&](absl::string_view surface) {
    CHECK_OK(text.Set(surface));
    return surface.size() == FindOovSpan(text).size();
  };

  for (size_t idx = 0; idx < dictionary.entries_size(); ++idx) {
    const Token& entry = dictionary.entries(idx);
    const bool is_lseq_candidate = IsJapaneseLseqCandidate(entry.surface());

    // We check the uppercase version as well because the analyzer does
    // case-folded lookup for OOV entries, so removing an uppercase LSEQ when a
    // lowercase non-LSEQ exists is not safe: it would always resolve to the
    // lowercase non-LSEQ.
    const std::string upper_surface = absl::AsciiStrToUpper(entry.surface());
    const bool is_lseq_candidate_upper =
        is_lseq_candidate || IsJapaneseLseqCandidate(upper_surface);

    if (!is_lseq_candidate && !is_lseq_candidate_upper) {
      continue;
    }

    if (entry.keep()) {
      ambiguous_surfaces.insert(entry.surface());
      ambiguous_surfaces.insert(upper_surface);
      continue;
    }

    // We cannot remove an entry if the lattice populator would not create a
    // single unknown node for it (e.g. mixed-case words with lower-then-upper
    // like "iOS" that are split by MatchUnknown). Removing such dictionary
    // entries would change the segmentation, causing a training-inference
    // mismatch.
    if (!is_single_unknown_node(entry.surface())) {
      ambiguous_surfaces.insert(entry.surface());
      ambiguous_surfaces.insert(upper_surface);
    }

    const std::string pron = ConcatTokenProns(entry);
    if (pron != ToLseq(is_lseq_candidate ? entry.surface() : upper_surface)) {
      ambiguous_surfaces.insert(entry.surface());
      ambiguous_surfaces.insert(upper_surface);
      continue;
    }

    if (!is_lseq_candidate) {
      ambiguous_surfaces.insert(entry.surface());
      continue;
    }

    surface_to_token[entry.surface()].push_back(idx);
  }
  LseqTokenIndices result;
  std::vector<size_t> lseq_token_indices;
  for (const auto& [surface, token_indices] : surface_to_token) {
    if (ambiguous_surfaces.contains(surface)) {
      result.ambiguous_lseq_indices.insert(result.ambiguous_lseq_indices.end(),
                                           token_indices.begin(),
                                           token_indices.end());
    } else {
      result.unambiguous_lseq_indices.insert(
          result.unambiguous_lseq_indices.end(), token_indices.begin(),
          token_indices.end());
    }
  }
  return result;
}

absl::Status AddTrainingExample(const Token& token, TrainingCorpus* corpus) {
  AnnotatedSentence& sentence = *corpus->add_sentences();
  Token& training_token = *sentence.add_tokens();
  training_token.set_surface(token.surface());
  *training_token.mutable_pron_parts() = token.pron_parts();
  if (training_token.pron_parts_size() == 1 &&
      !training_token.pron_parts(0).lex_accent_type().empty()) {
    // If there is a single pron part and it has lexical accent,
    // add a pitch accent training example.
    Token::PronPart& part = *training_token.mutable_pron_parts(0);
    part.mutable_accent()->set_begin_group(true);
    part.mutable_accent()->set_type(part.lex_accent_type(0));
    const std::size_t num_moras = LengthInMora(part.pron());
    if (num_moras < part.accent().type()) {
      ABSL_ASSIGN_OR_RETURN(std::string ltsv,
                            ToLTSV(token, kLTSVDictionaryFlags));
      LOG(WARNING) << "Invalid accent type " << part.accent().type()
                   << " for a pron with " << num_moras << " moras:" << ltsv;
      part.mutable_accent()->set_type(num_moras);
    }
  }
  for (Token::PronPart& part : *training_token.mutable_pron_parts()) {
    part.clear_lex_accent_type();
  }
  training_token.set_token_type(Token::COMPOUND);
  return absl::OkStatus();
}

// Transform to the LSEQ-generated pron parts for pitch accent model
// consistency.
absl::Status TransformToVerbalizedLseq(Token& token) {
  token.clear_pron_parts();
  token.mutable_pron_parts()->Reserve(token.surface().size());
  for (const char letter : token.surface()) {
    auto& pron_part = *token.add_pron_parts();
    std::optional<PronAndLexAccent> letter_pron = VerbalizeAsciiLetter(letter);
    if (!letter_pron.has_value()) {
      return absl::StatusBuilder(absl::StatusCode::kInternal)
             << "Failed to verbalize [" << letter << "] in [" << token.surface()
             << "]";
    }
    pron_part.set_pron(letter_pron->pron);
    if (token.surface().size() > 1) {
      pron_part.set_spelling(absl::string_view(&letter, 1));
    }
    if (letter_pron->has_accent()) {
      pron_part.mutable_lex_accent_type()->Add(letter_pron->accent);
    }
  }
  return absl::OkStatus();
}

}  // namespace

absl::StatusOr<TextDictionary> DictionaryExtractLseq(TextDictionary& dictionary,
                                                     TrainingCorpus& corpus) {
  TextDictionary lseq_dictionary;
  LseqTokenIndices lseq_indices = GetLseqTokenIndices(dictionary);
  absl::c_sort(lseq_indices.unambiguous_lseq_indices,
               gtl::OrderBy([&dictionary](size_t idx) {
                 return absl::string_view(dictionary.entries(idx).surface());
               }));
  for (const size_t idx : lseq_indices.unambiguous_lseq_indices) {
    *lseq_dictionary.add_entries() = dictionary.entries(idx);
  }

  // Normalize unambiguous LSEQs and add them as pitch accent training examples.
  ABSL_ASSIGN_OR_RETURN(
      lseq_dictionary,
      NormalizeJapaneseLexicon(lseq_dictionary, NormalizeJapaneseLexiconOptions{
                                                    .remove_mecab_info = true,
                                                }));
  for (Token& token : *lseq_dictionary.mutable_entries()) {
    ABSL_RETURN_IF_ERROR(AddTrainingExample(token, &corpus));
    ABSL_RETURN_IF_ERROR(TransformToVerbalizedLseq(token));
  }

  // Normalize ambiguous LSEQs.
  for (size_t idx : lseq_indices.ambiguous_lseq_indices) {
    Token& token = *dictionary.mutable_entries(idx);
    ABSL_RETURN_IF_ERROR(TransformToVerbalizedLseq(token));
  }

  // Remove unambiguous LSEQs.
  absl::c_sort(lseq_indices.unambiguous_lseq_indices);
  mecari::RemoveAt(dictionary.mutable_entries(),
                   lseq_indices.unambiguous_lseq_indices);

  LOG(INFO) << "DictionaryExtractLseq: Extracted "
            << strings::SimpleItoaWithCommas(lseq_dictionary.entries_size())
            << " unambiguous LSEQ entries, normalized "
            << strings::SimpleItoaWithCommas(
                   lseq_indices.ambiguous_lseq_indices.size())
            << " entries";

  return lseq_dictionary;
}

}  // namespace mecari
