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

// Builds JapaneseModelBaseData (standalone populator-only model data).

#include <string>

#include "absl/flags/flag.h"
#include "absl/log/check.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/types/span.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "gloop/base/init_google.h"
#include "google/protobuf/any.pb.h"
#include "mecari/corpus.pb.h"
#include "mecari/filesystem.h"
#include "mecari/io.h"
#include "mecari/japanese_lattice_populator_data_builder.h"
#include "mecari/japanese_model_base.lite.fbs.h"
#include "mecari/japanese_populator_resources_flags.h"
#include "mecari/lexicon/builder/japanese_dictionary_builder.h"
#include "mecari/pron_type.h"

ABSL_FLAG(std::string, dictionary, "",
          "A comma-separated list of dictionary .ltsv(.xz) file globs. "
          "These dictionaries will be pruned to exclude prons that do not "
          "appear in the training data for surfaces that do appear in the "
          "training data with a different non-* pron.");
ABSL_FLAG(mecari::PronType, pron_type, mecari::PronType::kProns,
          "Pronunciation type: prons, readings, or tenji");
ABSL_FLAG(std::string, output, "", "Output path");

namespace mecari {
namespace {

absl::Status Run() {
  const std::string output_path = absl::GetFlag(FLAGS_output);
  QCHECK(!output_path.empty()) << "--output is required";

  flatbuffers::FlatBufferBuilder dictionary_fbb;
  ABSL_ASSIGN_OR_RETURN(
      TextDictionary text_dictionary,
      io::LoadTextDictionaryFromFile(absl::GetFlag(FLAGS_dictionary)));
  ABSL_ASSIGN_OR_RETURN(
      const auto dictionary_offset,
      JapaneseDictionaryBuilder::Build(text_dictionary, &dictionary_fbb));
  dictionary_fbb.Finish(dictionary_offset);

  flatbuffers::FlatBufferBuilder fbb;
  ABSL_ASSIGN_OR_RETURN(
      const auto lattice_populator_offset,
      BuildNestedJapaneseLatticePopulatorDataFromFiles(
          dictionary_fbb,
          absl::GetFlag(FLAGS_japanese_suffix_word_verbalizer_data_path),
          absl::GetFlag(FLAGS_japanese_monetary_data_path),
          absl::GetFlag(FLAGS_japanese_time_zone_data_path),
          absl::GetFlag(FLAGS_foreign_to_kana_model_path),
          PronTypeToJapaneseOutputType(absl::GetFlag(FLAGS_pron_type)), &fbb));

  fbb.Finish(CreateJapaneseAnalyzerBaseData(fbb, lattice_populator_offset),
             JapaneseAnalyzerBaseDataIdentifier());

  return filesystem::SetContents(
      output_path, absl::MakeSpan(fbb.GetBufferPointer(), fbb.GetSize()));
}

}  // namespace
}  // namespace mecari

int main(int argc, char* argv[]) {
  InitGoogle(argv[0], &argc, &argv, /*remove_flags=*/true);
  CHECK_OK(mecari::Run());
  return 0;
}
