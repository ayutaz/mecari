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

#ifndef MECARI_IO_H_
#define MECARI_IO_H_

#include <functional>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "mecari/corpus.pb.h"
#include "mecari/pron_converter/pron_aligner_data.h"
#include "mecari/pron_type.h"

namespace mecari::io {

// Reads a text or text.xz file and passes each line to the given lambda.
absl::Status ReadTextOrXzFileLines(absl::string_view path,
                                   std::function<void(absl::string_view)> fn);
absl::Status ReadTextOrXzFileLinesWithStatus(
    absl::string_view path, std::function<absl::Status(absl::string_view)> fn);

// Parses `token` from an LTSV line.
absl::Status ParseTokenFromLTSV(absl::string_view line, Token* entry);
absl::StatusOr<Token> ParseTokenFromLTSV(absl::string_view line);

// Returns build info.
std::string GetBuildInfo();

// Returns all filenames matching the glob pattern in `filename`.
// `filename` accepts comma-separated multiple files and file glob.
absl::StatusOr<std::vector<std::string>> GetFilenames(
    absl::string_view filename);

// Loads/Saves training corpus in the mcorpus format.
absl::Status LoadMcorpus(absl::string_view filename,
                         TrainingCorpus* training_corpus,
                         bool add_line_summary);
absl::Status SaveMcorpus(const TrainingCorpus& training_corpus,
                         absl::string_view filename);

// Loads a training corpus from an .ltsv or .ltsv.xz file.
absl::Status LoadTrainingCorpusFromLTSV(absl::string_view filename,
                                        TrainingCorpus* training_corpus);

// Appends a training corpus from the given LTSV contents to `training_corpus`.
absl::Status LoadTrainingCorpusFromLTSVString(absl::string_view contents,
                                              TrainingCorpus* training_corpus);

// Saves the training corpus in LTSV format.
absl::Status SaveTrainingCorpusAsLTSV(absl::string_view filename,
                                      const TrainingCorpus& training_corpus);

// Saves the training corpus in LTSV format unless it is empty.
// If empty, deletes the existing file if there is one and does not save.
absl::Status SaveOrDeleteIfEmptyTrainingCorpusAsLTSV(
    absl::string_view filename, const TrainingCorpus& training_corpus);

// Loads the training corpus from LTSV, LTSV.xz, or mcorpus file(s).
// The filename argument can contain multiple comma-separated file globs.
absl::Status LoadTrainingCorpusFromFile(absl::string_view filename,
                                        TrainingCorpus* training_corpus);

// Appends a training corpus from the given file to `training_corpus`.
// `filename` for format detection and in error messages.
absl::Status LoadTrainingCorpusFromContents(
    absl::string_view contents, TrainingCorpus* training_corpus,
    absl::string_view filename = "in-memory.ltsv");

absl::StatusOr<TrainingCorpus> LoadTrainingCorpusFromFile(
    absl::string_view filename);

// Loads/Saves dictionary as LTSV
absl::Status LoadTextDictionaryFromFile(
    absl::string_view filename, PronType pron_type,
    TextDictionary* text_dictionary,
    const japanese_pron_aligner::PronAlignerData* pron_aligner_data = nullptr);

absl::StatusOr<TextDictionary> LoadTextDictionaryFromFile(
    absl::string_view filename, PronType pron_type = PronType::kProns,
    const japanese_pron_aligner::PronAlignerData* pron_aligner_data = nullptr);

absl::Status SaveTextDictionaryAsLTSV(absl::string_view filename,
                                      const TextDictionary& text_dictionary);

absl::Status ConcatenateTextDictionaries(
    std::vector<absl::StatusOr<TextDictionary>> dictionaries,
    TextDictionary* text_dictionary);

}  // namespace mecari::io
#endif  // MECARI_IO_H_
