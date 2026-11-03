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

#include <cstddef>
#include <string>

#include "absl/log/check.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "benchmark/benchmark.h"
#include "mecari/foreign_script/foreign_to_kana/romaji_to_kana.h"

namespace mecari::foreign_to_kana {
namespace {

const absl::string_view kTokens[]{
    "sakura",         "a-",          "ka-",
    "kappa",          "ka'",         "akuthibu",
    "join.",          "join.araibu", "zwi",
    "gugu.ru",        "di-pumaindo", "in.akuthibu",
    "sumato",         "saida-",      "appuru",
    "banana",         "biterubi",    "konsutoreinto",
    "pasu",           "arugorizumu", "konpyu-ta",
    "saiensu",        "tekunoroji-", "a-thifisharu",
    "interijensu",    "mashin",      "ra-nin.gu",
    "nyu-raru",       "nettowa-ku",  "puroseshin.gu",
    "ran.ge-ji",      "shisutemu",   "deberoppumento",
    "puroguramin.gu", "sofutowea",   "ha-dowea",
    "de-tabe-su",     "infome-shon", "ocha",
    "girisha",
};

void BM_RomajiToHiragana(benchmark::State& state) {
  size_t total_tokens_size = 0;
  for (const absl::string_view token : kTokens) {
    total_tokens_size += token.size();
  }

  for (auto _ : state) {
    for (const absl::string_view token : kTokens) {
      absl::StatusOr<std::string> result = RomajiToHiragana(token);
      CHECK_OK(result.status());
      benchmark::DoNotOptimize(result.value());
    }
  }
  state.SetBytesProcessed(state.iterations() * total_tokens_size);
  state.SetItemsProcessed(state.iterations() * std::size(kTokens));
}

BENCHMARK(BM_RomajiToHiragana);

}  // namespace
}  // namespace mecari::foreign_to_kana
