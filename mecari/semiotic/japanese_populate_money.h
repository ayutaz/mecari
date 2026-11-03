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

#ifndef MECARI_SEMIOTIC_JAPANESE_POPULATE_MONEY_H_
#define MECARI_SEMIOTIC_JAPANESE_POPULATE_MONEY_H_

#include <vector>

#include "absl/types/span.h"
#include "mecari/semiotic/japanese_monetary_data/japanese_monetary_data.h"
#include "mecari/semiotic/japanese_numeric_spans.h"
#include "mecari/semiotic/japanese_semiotic_populator.h"

namespace mecari {

void PopulateMoney(const JapaneseMonetaryData& monetary_data,
                   absl::Span<const NumericSpan> numeric_spans,
                   SemioticPopulator* semiotic_populator);

}  // namespace mecari

#endif  // MECARI_SEMIOTIC_JAPANESE_POPULATE_MONEY_H_
