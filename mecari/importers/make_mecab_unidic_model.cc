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

#include "mecari/importers/make_mecab_unidic_model.h"

#include <array>
#include <string>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_set.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"
#include "mecari/filesystem.h"
#include "mecari/importers/import.h"
#include "mecari/io.h"
#include "mecari/lexicon/builder/japanese_dictionary_builder.h"
#include "mecari/lexicon/dictionary_prune.h"
#include "mecari/mecab_mozc/transition_matrix_build_from_mecab.h"
#include "mecari/pron_converter/pron_aligner_data.h"
#include "mecari/pron_type.h"
#include "mecari/proto_util.h"

namespace mecari {

namespace {

const std::array<absl::string_view, 3> kPossibleMatrixDefFiles = {
    "matrix.bin", "matrix.bin.xz", "matrix.def"};

absl::StatusOr<std::string> FindMatrixDefFile(absl::string_view unidic_dir) {
  for (absl::string_view file : kPossibleMatrixDefFiles) {
    const std::string path = absl::StrCat(unidic_dir, "/", file);
    if (filesystem::Exists(path).value_or(false)) return path;
  }
  return absl::StatusBuilder(absl::StatusCode::kNotFound)
         << "Matrix definition file (one of: "
         << absl::StrJoin(kPossibleMatrixDefFiles, ", ")
         << ") not found or access denied in " << unidic_dir;
}

// Removes dictionary entries without attributes when they are also present with
// attributes.
void RemoveDuplicatesWithoutAttributes(TextDictionary* text_dictionary) {
  absl::flat_hash_set<std::string> entries_with_attributes;
  std::vector<std::pair<std::string, int>> entries_without_attributes;

  const auto& entries = text_dictionary->entries();
  for (int i = 0; i < entries.size(); ++i) {
    const auto& entry = entries[i];
    std::string surface_pron = absl::StrCat(
        entry.surface(), "\t",
        absl::StrJoin(entry.pron_parts(), " ",
                      [](std::string* out, const Token::PronPart& part) {
                        out->append(part.pron());
                      }));
    if (entry.lid() != 0 || entry.rid() != 0 || entry.cost() != 0 ||
        entry.keep() || !entry.tags().empty()) {
      entries_with_attributes.insert(std::move(surface_pron));
    } else {
      entries_without_attributes.emplace_back(std::move(surface_pron), i);
    }
  }

  std::vector<int> to_remove;
  for (const auto& it : entries_without_attributes) {
    if (entries_with_attributes.contains(it.first)) {
      to_remove.push_back(it.second);
      LOG(INFO) << "  Removing " << it.first << " from the Mecab dictionary";
    }
  }
  const int num_removed =
      mecari::RemoveAt(text_dictionary->mutable_entries(), to_remove);
  if (num_removed > 0)
    LOG(INFO) << "Removed " << num_removed
              << " dictionary entries without Mecab attributes that are"
                 " duplicates of entries with Mecab attributes";
}

}  // namespace

absl::StatusOr<MakeMecabUnidicModelResult> MakeMecabUnidicModel(
    absl::string_view unidic_dir, PronType pron_type,
    absl::string_view dictionary_paths,
    const japanese_pron_aligner::PronAlignerData* pron_aligner_data) {
  TextDictionary text_dictionary;
  if (dictionary_paths.empty()) {
    ABSL_RETURN_IF_ERROR(import::LoadUnidicDictionary(
        absl::StrCat(unidic_dir, "/lex.csv"), pron_type, &text_dictionary,
        pron_aligner_data));
  } else {
    ABSL_ASSIGN_OR_RETURN(text_dictionary,
                          io::LoadTextDictionaryFromFile(
                              dictionary_paths, pron_type, pron_aligner_data));
    RemoveDuplicatesWithoutAttributes(&text_dictionary);
  }
  ABSL_RETURN_IF_ERROR(CaseFoldDictionary(&text_dictionary));

  MakeMecabUnidicModelResult result;
  {
    ABSL_ASSIGN_OR_RETURN(
        const auto offset,
        JapaneseDictionaryBuilder::Build(text_dictionary, &result.dictionary,
                                         /*populate_mecab_context_info=*/true));
    result.dictionary.Finish(offset);
  }

  {
    ABSL_ASSIGN_OR_RETURN(const std::string matrix_def_file,
                          FindMatrixDefFile(unidic_dir));
    LOG(INFO) << "Loading MeCab UniDic transition matrix from:\n"
              << matrix_def_file;
    ABSL_ASSIGN_OR_RETURN(
        const auto matrix_offset,
        BuildTransitionMatrixFromMeCabFiles(
            matrix_def_file, absl::StrCat(unidic_dir, "/unk.def"),
            &result.transition_matrix));
    result.transition_matrix.Finish(matrix_offset);
  }
  return result;
}

}  // namespace mecari
