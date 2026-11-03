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

#include "mecari/fuzzy_pron/japanese_fuzzy_pron_match.h"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/btree_map.h"
#include "absl/container/inlined_vector.h"
#include "absl/strings/string_view.h"
#include "marisa/agent.h"
#include "marisa/keyset.h"
#include "marisa/trie.h"
#include "subako_nlp/unicode/utf8_decode.h"

namespace mecari {
namespace {
using ::subako_nlp::DecodeUtf8;
}  // namespace

int FuzzyPronMatch(absl::string_view pron1, absl::string_view pron2,
                   MatchedAlignments* alignments) {
  int consumed = 0;
  const int result = FuzzyPronStartsWith(pron1, pron2, &consumed, alignments);
  if (consumed == pron1.size()) return result;
  return 0;
}

int FuzzyPronStartsWith(absl::string_view text, absl::string_view prefix,
                        int* consumed, MatchedAlignments* alignments) {
  class CharMatcher {
   public:
    CharMatcher() {
      // Set of strings that have the same prons.
      static const auto* kRules = new std::vector<std::vector<const char*>>({
          {"ああ", "あぁ", "あー"},
          {"かあ", "かぁ", "かー"},
          {"さあ", "さぁ", "さー"},
          {"たあ", "たぁ", "たー"},
          {"なあ", "なぁ", "なー"},
          {"はあ", "はぁ", "はー"},
          {"まあ", "まぁ", "まー"},
          {"やあ", "やぁ", "やー"},
          {"らあ", "らぁ", "らー"},
          {"わあ", "わぁ", "わー"},
          {"があ", "がぁ", "がー"},
          {"ざあ", "ざぁ", "ざー"},
          {"だあ", "だぁ", "だー"},
          {"ばあ", "ばぁ", "ばー", "ゔぁあ", "ゔぁぁ", "ゔぁー"},
          {"ぱあ", "ぱぁ", "ぱー"},

          {"いい", "いぃ", "いー", "いひ"},
          {"きい", "きぃ", "きー"},
          {"しい", "しぃ", "しー"},
          {"ちい", "ちぃ", "ちー"},
          {"にい", "にぃ", "にー"},
          {"ひい", "ひぃ", "ひー"},
          {"みい", "みぃ", "みー"},
          {"りい", "りぃ", "りー"},
          {"ぎい", "ぎぃ", "ぎー"},
          {"じい", "じぃ", "じー", "ぢい", "ぢぃ", "ぢー"},
          {"びい", "びぃ", "びー", "ゔぃい", "ゔぃぃ", "ゔぃー"},
          {"ぴい", "ぴぃ", "ぴー"},

          {"うう", "うぅ", "うー", "うふ"},
          {"くう", "くぅ", "くー", "くふ"},
          {"すう", "すぅ", "すー", "すふ"},
          {"つう", "つぅ", "つー", "つふ"},
          {"ぬう", "ぬぅ", "ぬー", "ぬふ"},
          {"ふう", "ふぅ", "ふー"},
          {"むう", "むぅ", "むー", "むふ"},
          {"ゆう", "ゆぅ", "ゆー", "ゆふ"},
          {"るう", "るぅ", "るー", "るふ"},
          {"ゔう", "ゔぅ", "ゔー"},
          {"ぐう", "ぐぅ", "ぐー", "ぐふ"},
          {"ずう", "ずぅ", "ずー", "づう", "づぅ", "づー", "ずふ", "づふ"},
          {"ぶう", "ぶぅ", "ぶー", "ぶふ"},
          {"ぷう", "ぷぅ", "ぷー", "ぷふ"},
          {"ぅう", "ぅぅ", "ぅー"},
          {"ゅう", "ゅぅ", "ゅー"},

          {"えい", "えぃ", "ええ", "えぇ", "えー"},
          {"けい", "けぃ", "けえ", "けぇ", "けー"},
          {"せい", "せぃ", "せえ", "せぇ", "せー"},
          {"てい", "てぃ", "てえ", "てぇ", "てー"},
          {"ねい", "ねぃ", "ねえ", "ねぇ", "ねー"},
          {"へい", "へぃ", "へえ", "へぇ", "へー"},
          {"めい", "めぃ", "めえ", "めぇ", "めー"},
          {"れい", "れぃ", "れえ", "れぇ", "れー"},
          {"げい", "げぃ", "げえ", "げぇ", "げー"},
          {"ぜい", "ぜぃ", "ぜえ", "ぜぇ", "ぜー"},
          {"でい", "でぃ", "でえ", "でぇ", "でー"},
          {"べい", "べぃ", "べえ", "べぇ", "べー", "ゔぇい", "ゔぇぃ", "ゔぇー",
           "ゔぇえ", "ゔぇぇ", "ゔぇー"},
          {"ぺい", "ぺぃ", "ぺえ", "ぺぇ", "ぺー"},
          {"ぇい", "ぇぃ", "ぇえ", "ぇぇ", "ぇー"},

          {"おう", "おぅ", "おお", "おぉ", "おー", "あう", "あふ", "おふ",
           "わう", "わふ", "をう", "をふ", "をう", "をぅ", "をお", "をぉ",
           "はう"},
          {"こう", "こぅ", "こお", "こぉ", "こー", "かう", "かふ", "くわう",
           "こふ"},
          {"そう", "そぅ", "そお", "そぉ", "そー", "さう", "さふ", "そふ"},
          {"とう", "とぅ", "とお", "とぉ", "とー", "たう", "たふ", "とふ"},
          {"のう", "のぅ", "のお", "のぉ", "のー", "なう", "なふ", "のふ"},
          {"ほう", "ほぅ", "ほお", "ほぉ", "ほー", "はう", "はふ", "ほふ"},
          {"もう", "もぅ", "もお", "もぉ", "もー", "まう", "まふ", "もふ"},
          {"よう", "よぅ", "よお", "よぉ", "よー", "やう", "やふ", "よふ",
           "えう", "えふ"},
          {"ろう", "ろぅ", "ろお", "ろぉ", "ろー", "らう", "らふ", "ろふ"},
          {"ごう", "ごぅ", "ごお", "ごぉ", "ごー", "がう", "がふ", "ぐわう",
           "ごふ"},
          {"ぞう", "ぞぅ", "ぞお", "ぞぉ", "ぞー", "ざう", "ざふ", "ぞふ"},
          {"どう", "どぅ", "どお", "どぉ", "どー", "だう", "だふ", "どふ"},
          {"ぼう", "ぼぅ", "ぼお", "ぼぉ", "ぼー", "ばう", "ばふ", "ぼふ",
           "ゔぉう", "ゔぉぅ", "ゔぉー", "ゔぉお", "ゔぉぉ", "ゔぉー"},
          {"ぽう", "ぽぅ", "ぽお", "ぽぉ", "ぽー", "ぱう", "ぱふ", "ぽふ"},
          {"ぉう", "ぉぅ", "ぉお", "ぉぉ", "ぉー"},
          {"ょう", "ょぅ", "ょお", "ょぉ", "ょー"},

          {"ゔ", "ぶ"},
          {"ゔぁ", "ば"},
          {"ゔぃ", "び"},
          {"ゔぇ", "べ"},
          {"ゔぉ", "ぼ"},

          {"は", "わ"},
          {"ひ", "い"},
          {"ふ", "う"},
          {"へ", "え"},
          {"ほ", "お"},
          {"じ", "ぢ"},
          {"ず", "づ"},
          {"お", "を"},
          {"い", "ゐ"},
          {"え", "ゑ"},
          {"か", "くわ", "くゎ"},
          {"が", "ぐわ", "ぐゎ"},
          {"ん", "む"},
          {"うぁ", "わ"},

          // Disallowed due to many false positives.
          // e.g. 三叉 みつまた != みっまた.
          // {"つ", "っ"},

          {"きゃ", "きや"},
          {"ぎゃ", "ぎや"},
          {"しゃ", "しや"},
          {"じゃ", "じや", "ぢや", "ぢゃ"},
          {"ちゃ", "ちや"},
          {"にゃ", "にや"},
          {"ひゃ", "ひや"},
          {"びゃ", "びや"},
          {"ぴゃ", "ぴや"},
          {"みゃ", "みや"},
          {"りゃ", "りや"},

          {"きゃあ", "きゃー"},
          {"ぎゃあ", "ぎゃー"},
          {"しゃあ", "しゃー"},
          {"じゃあ", "じゃー", "ぢゃあ", "ぢゃー"},
          {"ちゃあ", "ちゃー"},
          {"にゃあ", "にゃー"},
          {"ひゃあ", "ひゃー"},
          {"びゃあ", "びゃー"},
          {"ぴゃあ", "ぴゃー"},
          {"みゃあ", "みゃー"},
          {"りゃあ", "りゃー"},

          {"きゅ", "きゆ"},
          {"ぎゅ", "ぎゆ"},
          {"しゅ", "しゆ"},
          {"じゅ", "じゆ", "ぢゆ", "ぢゅ"},
          {"ちゅ", "ちゆ"},
          {"にゅ", "にゆ"},
          {"ひゅ", "ひゆ"},
          {"びゅ", "びゆ"},
          {"ぴゅ", "ぴゆ"},
          {"みゅ", "みゆ"},
          {"りゅ", "りゆ"},

          {"きょ", "きよ"},
          {"ぎょ", "ぎよ"},
          {"しょ", "しよ"},
          {"じょ", "じよ", "ぢよ", "ぢょ"},
          {"ちょ", "ちよ"},
          {"にょ", "によ"},
          {"ひょ", "ひよ"},
          {"びょ", "びよ"},
          {"ぴょ", "ぴよ"},
          {"みょ", "みよ"},
          {"りょ", "りよ"},

          // グアバ https://ja.wikipedia.org/wiki/%E3%82%B0%E3%82%A2%E3%83%90
          {"ぐぁ", "ぐあ", "ぐゎ"},

          {"きゅう", "きう", "きふ", "きゆう", "きゅー"},
          {"ぎゅう", "ぎう", "ぎふ", "ぎゆう", "ぎゅー"},
          {"しゅう", "しう", "しふ", "しゆう", "しゅー"},
          {"じゅう", "じう", "じふ", "じゆう", "ぢう", "ぢふ", "ぢゆう",
           "じゅー", "ぢゅー", "ぢゅう", "ぢゅー"},
          {"ちゅう", "ちう", "ちふ", "ちゆう", "ちゅー"},
          {"にゅう", "にう", "にふ", "にゆう", "にゅー"},
          {"ひゅう", "ひう", "ひふ", "ひゆう", "ひゅー"},
          {"びゅう", "びう", "びふ", "びゆう", "びゅー"},
          {"ぴゅう", "ぴう", "ぴふ", "ぴゆう", "ぴゅー"},
          {"みゅう", "みう", "みふ", "みゆう", "みゅー"},
          {"ゆう", "いう", "いふ", "ゆう", "ゆふ", "ゆー"},
          {"りゅう", "りう", "りふ", "りゆう", "りゅー"},
          {"きょう", "けう", "けふ", "きやう", "きよう", "きょー", "きよー",
           "きやふ", "きよふ"},
          {"ぎょう", "げう", "げふ", "ぎやう", "ぎよう", "ぎょー", "ぎよー",
           "ぎやふ", "ぎよふ"},
          {"しょう", "せう", "せふ", "しやう", "しよう", "しょー", "しよー",
           "しよふ", "しやふ"},
          {"じょう", "ぜう",   "ぜふ",   "じやう", "じよう", "ぢやう", "ぢよう",
           "でう",   "でふ",   "ぢょう", "でう",   "でふ",   "じょー", "ぢょー",
           "じよふ", "じやふ", "ぢよふ", "ぢやふ", "じよー", "ぢよー"},
          {"ちょう", "てう", "てふ", "ちやう", "ちよう", "ちょー", "ちよー",
           "ちよふ", "ちやふ"},
          {"にょう", "ねう", "ねふ", "にやう", "によう", "にょー", "によー",
           "にやふ", "によふ"},
          {"ひょう", "へう", "へふ", "ひやう", "ひよう", "ひょー", "ひよー",
           "ひやふ", "ひよふ"},
          {"びょう", "べう", "べふ", "びやう", "びよう", "びょー", "びよー",
           "びやふ", "びよふ"},
          {"ぴょう", "ぺう", "ぺふ", "ぴやう", "ぴよう", "ぴょー", "ぴよー",
           "ぴやふ", "ぴよふ"},
          {"みょう", "めう", "めふ", "みやう", "みよう", "みょー", "みよー",
           "みやふ", "みよふ"},
          {"りょう", "れう", "れふ", "りやう", "りよう", "りょー", "りよー",
           "りやふ", "りよふ"},
      });

      absl::btree_map<absl::string_view, absl::InlinedVector<int, 2>> data_map;
      for (int i = 0; i < kRules->size(); ++i)
        for (const char* p : (*kRules)[i]) data_map[p].emplace_back(i);

      marisa::Keyset keyset;
      for (const auto& it : data_map)
        keyset.push_back(it.first.data(), it.first.size());
      trie_.build(keyset);

      data_.resize(keyset.num_keys());
      std::size_t i = 0;
      for (auto& it : data_map) {
        auto& v = it.second;
        absl::c_sort(v);  // dedup
        v.erase(std::unique(v.begin(), v.end()), v.end());
        data_[keyset[i].id()] = std::move(v);
        ++i;
      }
    }

    int Match(absl::string_view* prefix1, absl::string_view* prefix2) const {
      std::size_t mblen1, mblen2;
      std::size_t max_matched_len = 0;
      marisa::Agent agent1;
      agent1.set_query(prefix1->data(), prefix1->size());
      while (trie_.common_prefix_search(agent1)) {
        const std::size_t len1 = agent1.key().length();
        const std::size_t id1 = agent1.key().id();

        marisa::Agent agent2;
        agent2.set_query(prefix2->data(), prefix2->size());
        while (trie_.common_prefix_search(agent2)) {
          const std::size_t len2 = agent2.key().length();
          // Skip when seeing the same prefix.
          if (prefix1->substr(0, len1) == prefix2->substr(0, len2)) continue;

          const std::size_t total_len = len1 + len2;
          if (total_len <= max_matched_len) continue;

          const auto& v2s = data_[agent2.key().id()];
          for (const int v1 : data_[id1]) {
            for (const int v2 : v2s) {
              if (v1 == v2) {
                max_matched_len = total_len;
                mblen1 = len1;
                mblen2 = len2;
              }
            }
          }
        }
      }
      auto success = [&]() {
        prefix1->remove_prefix(mblen1);
        prefix2->remove_prefix(mblen2);
      };

      if (max_matched_len > 0) {
        success();
        return 1;
      }

      if (DecodeUtf8(*prefix1, &mblen1) == DecodeUtf8(*prefix2, &mblen2)) {
        success();
        return 2;
      }

      return 0;
    }

    std::vector<absl::InlinedVector<int, 2>> data_;
    marisa::Trie trie_;
  };

  static const auto* matcher = new CharMatcher;

  int total_score = 0;
  absl::string_view original_text = text;
  absl::string_view original_prefix = prefix;

  auto add_alignments = [&]() {
    if (alignments)
      alignments->emplace_back(original_text.size() - text.size(),
                               original_prefix.size() - prefix.size());
  };

  if (alignments) alignments->clear();
  while (!prefix.empty() && !text.empty()) {
    add_alignments();
    const int score = matcher->Match(&prefix, &text);
    if (score == 0) break;
    total_score += score;
  }

  add_alignments();

  if (consumed) *consumed = original_text.size() - text.size();
  if (!prefix.empty()) return 0;

  return total_score;
}

}  // namespace mecari
