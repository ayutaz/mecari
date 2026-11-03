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

#ifndef MECARI_IMPORTERS_BOOTSTRAP_TRAINING_DATA_H_
#define MECARI_IMPORTERS_BOOTSTRAP_TRAINING_DATA_H_

#include "absl/status/status.h"
#include "mecari/corpus.pb.h"
#include "mecari/pron_type.h"

namespace mecari::import {

absl::Status MarkInvalidBoundaryTokensAsLiteral(AnnotatedSentence* sentence);

// Merge numbers that are over-split by mozc, such as 1,000 and 8億4,000万.
// The resulting merged tokens have token type LITERAL and the "*" pron.
//
// Also marks time period tokens, such as "am" in "am3:00".
absl::Status MarkNumberTokensAsLiteral(AnnotatedSentence* sentence);

// Marks foreign affixes such as "z'haus" and "L'Anniversary" as literal.
// This is because Mozc splits them into 2 tokens ([z'][haus]) and the first
// token is literal.
absl::Status MarkForeignAffixAsLiteral(AnnotatedSentence* sentence);

// Fixes the pron of parenthesized day of the week.
// For example, in "2016年4月1日 (月)", the reading of 月 is changed from つき
// to げつよーび.
absl::Status FixParenthesizedDayOfTheWeek(PronType pron_type,
                                          AnnotatedSentence* sentence);

// Fixes some 降り instances that mozc is not good at disambiguating.
absl::Status FixOriFuriHomograph(AnnotatedSentence* sentence);

// [後]{ご}から → [後]{あと}から
absl::Status FixAtoKaraHomograph(AnnotatedSentence& sentence);

// 米ドル{あめりかどる} => 米ドル{べーどる}
// 英ポンド{いぎりす ぽんど} => 英ドル{えー ぽんど}
absl::Status CanonicalizeCurrencyProns(PronType pron_type,
                                       AnnotatedSentence* sentence);

// NHK: えぬえいちけー => えぬえちけー
absl::Status FixNhkPron(PronType pron_type, AnnotatedSentence* sentence);

// Marks prons of ASCII surfaces as "*" because Mozc isn't that good
// at predicting them.
absl::Status MarkAsciiAsLiteral(AnnotatedSentence* sentence);

// Applies all the fixes above in the correct order.
absl::Status ApplyBootstrapDataFixes(PronType pron_type,
                                     AnnotatedSentence* sentence);

// Removes tokens with empty surfaces. This should be done after normalization.
absl::Status RemoveTokensWithEmptySurface(AnnotatedSentence* sentence);

}  // namespace mecari::import

#endif  // MECARI_IMPORTERS_BOOTSTRAP_TRAINING_DATA_H_
