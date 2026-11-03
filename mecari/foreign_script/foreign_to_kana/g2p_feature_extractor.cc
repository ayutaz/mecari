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

#include "mecari/foreign_script/foreign_to_kana/g2p_feature_extractor.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mecari/foreign_script/foreign_to_kana/g2p_lattice.h"
#include "subako_nlp/structured_perceptron/feature.h"
#include "subako_nlp/structured_perceptron/feature_indexer.h"
#include "subako_nlp/text_lattice/text_lattice.h"
#include "subako_nlp/unicode/unicode_string.h"

namespace mecari::foreign_to_kana {
namespace {

char Lowercase(char c) { return c | 0x20; }

// Returns a boundary grapheme cluster or "" if the index is out of range.
absl::string_view ClusterAt(absl::Span<const absl::string_view> clusters,
                            int index) {
  if (index < 0 || index >= static_cast<int>(clusters.size())) return "";
  return clusters[index];
}

bool IsLowercaseLatinVowel(char c) {
  return c == 'a' || c == 'i' || c == 'u' || c == 'e' || c == 'o';
}

// Returns true if the first byte of `cluster` is a Latin vowel (a/e/i/o/u,
// case-insensitive). Returns false for consonants, digits, and non-ASCII.
bool IsLatinVowel(absl::string_view cluster) {
  if (cluster.empty()) return false;
  return IsLowercaseLatinVowel(Lowercase(cluster[0]));
}

// Returns true if the first byte of `cluster` is an ASCII letter that is not a
// Latin vowel (i.e. a consonant).
bool IsLatinConsonant(absl::string_view cluster) {
  if (cluster.empty()) return false;
  const char c = Lowercase(cluster[0]);
  if (c < 'a' || c > 'z') return false;
  return !IsLowercaseLatinVowel(c);
}

absl::string_view PhonClass(absl::string_view c) {
  if (c.empty()) return "";
  return IsLatinVowel(c) ? "V" : IsLatinConsonant(c) ? "C" : "X";
};

class FeatureAdder {
 public:
  static constexpr char kNameDelimiter = '=';
  static constexpr char kValuePartDelimiter = '/';

  FeatureAdder(std::string& fa_buf, subako_nlp::IndexedFloatFeatureVector& fv,
               subako_nlp::DebugFeatureVector* dfv,
               const subako_nlp::BaseFeatureIndexer& fi,
               bool include_all_in_debug = false)
      : buf_(&fa_buf),
        fv_(&fv),
        dfv_(dfv),
        fi_(&fi),
        include_all_in_debug_(include_all_in_debug) {
    fv_->clear();
    if (dfv_ != nullptr) {
      dfv_->clear();
    }
  }

  template <typename... Args>
  void Add(float w, absl::string_view name, Args&&... args) {
    buf_->clear();
    absl::StrAppend(buf_, name);
    *buf_ += kNameDelimiter;
    AppendJoined(*buf_, std::forward<Args>(args)...);
    Add(w, *buf_);
  }

  template <typename... Args>
  void Add(absl::string_view name, Args&&... args) {
    Add(1.0f, name, std::forward<Args>(args)...);
  }

  void Add(float value, absl::string_view key) {
    const subako_nlp::IndexedFloatFeature::IndexType idx = fi_->id(key);
    if (idx != subako_nlp::IndexedFloatFeature::kInvalidIndex) {
      fv_->push_back({idx, value});
      if (dfv_ != nullptr) {
        dfv_->push_back(subako_nlp::DebugFeature{std::string(key), value, idx,
                                                 fi_->GetWeight(idx) * value});
      }
    } else if (dfv_ != nullptr && include_all_in_debug_) {
      dfv_->push_back(
          subako_nlp::DebugFeature{std::string(key), value, idx, 0.0f});
    }
  }

 private:
  template <typename Arg, typename... Args>
  static void AppendJoined(std::string& out, Arg&& arg, Args&&... args) {
    absl::StrAppend(&out, std::forward<Arg>(arg));
    (..., (out += kValuePartDelimiter,
           absl::StrAppend(&out, std::forward<Args>(args))));
  }

  std::string* buf_;
  subako_nlp::IndexedFloatFeatureVector* fv_;
  subako_nlp::DebugFeatureVector* dfv_;
  const subako_nlp::BaseFeatureIndexer* fi_;
  bool include_all_in_debug_;
};

absl::string_view GetLeftGraphemes(const subako_nlp::UnicodeString& text,
                                   int count,
                                   absl::Span<const int> grapheme_to_cp,
                                   int end, int end_g) {
  const int begin_g = end_g - count;
  const int begin = grapheme_to_cp[begin_g];
  return text.utf8_slice(begin, end);
}

absl::string_view GetRightGraphemes(const subako_nlp::UnicodeString& text,
                                    int count,
                                    absl::Span<const int> grapheme_to_cp,
                                    int begin, int begin_g) {
  const int end_g = begin_g + count;
  const int end = grapheme_to_cp[end_g];
  return text.utf8_slice(begin, end);
}

int EstimateSyllableCount(absl::string_view text) {
  int syllable_count = 0;
  bool in_vowel = false;
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = Lowercase(text[i]);
    if (IsLowercaseLatinVowel(c) || c == 'y') {
      if (!in_vowel) {
        ++syllable_count;
        in_vowel = true;
      }
    } else {
      in_vowel = false;
    }
  }
  if (absl::EndsWith(text, "e")) --syllable_count;
  if (absl::EndsWith(text, "le") && text.size() >= 3 &&
      !IsLowercaseLatinVowel(text[text.size() - 3]) &&
      text[text.size() - 3] != 'y') {
    ++syllable_count;
  }
  return std::max(syllable_count, 0);
}

// Decomposes a romaji label into an abstract phonotactic shape (CV skeleton).
void GetRomajiShape(absl::string_view romaji, std::string& out) {
  for (const char c : romaji) {
    if (c == '-' || c == '\'' || c == '.') {
      out += c;
    } else if (IsLowercaseLatinVowel(c)) {
      out += 'V';
    } else {
      out += 'C';
    }
  }
}

void SetFeatureNameForPos(std::string& out, char name_char, int pos) {
  out.clear();
  out += name_char;
  out += '(';
  if (pos < 0) {
    out += '-';
    out += '0' + (-pos);
  } else {
    out += '0' + pos;
  }
  out += ')';
}

void SetFeatureNameForSlice(std::string& out, char name_char, int from,
                            int to) {
  out.clear();
  out += name_char;
  out += '(';
  if (from < 0) {
    out += '-';
    out += '0' + (-from);
  } else {
    out += '0' + from;
  }
  out += ',';
  if (to < 0) {
    out += '-';
    out += '0' + (-to);
  } else {
    out += '0' + to;
  }
  out += ')';
}

}  // namespace

void G2PFeatureExtractor::PopulateFeatures(
    absl::Span<const absl::string_view> grapheme_clusters,
    const subako_nlp::BaseFeatureIndexer& feature_indexer,
    subako_nlp::ReadOnlyTextLattice<G2PNode>* lattice, bool debug,
    bool include_all_in_debug) const {
  const subako_nlp::UnicodeString& text = lattice->text();
  const int num_graphemes = static_cast<int>(grapheme_clusters.size());

  // Build mapping from code point index to grapheme cluster index.
  std::vector<int> cp_to_grapheme(text.size() + 1, 0);
  std::vector<int> grapheme_to_cp(num_graphemes + 1, 0);
  {
    int cp_idx = 0;
    int utf8_len = 0;
    for (int g_idx = 0; g_idx < num_graphemes; ++g_idx) {
      grapheme_to_cp[g_idx] = cp_idx;
      utf8_len += grapheme_clusters[g_idx].size();
      const int next_cp_idx = text.utf8_to_code_point_index(utf8_len);
      std::fill(cp_to_grapheme.begin() + cp_idx,
                cp_to_grapheme.begin() + next_cp_idx, g_idx);
      cp_idx = next_cp_idx;
    }
  }
  grapheme_to_cp[num_graphemes] = text.size();
  cp_to_grapheme[text.size()] = num_graphemes;

  std::string phon_classes;
  phon_classes.reserve(num_graphemes);
  for (const auto& cluster : grapheme_clusters) {
    absl::StrAppend(&phon_classes, PhonClass(cluster));
  }

  // Temporary strings for building features.
  std::string fa_buf;
  fa_buf.reserve(256);
  std::string name;
  std::string name2;
  std::string val;
  std::string gr;
  std::string r_shape;
  std::string env;

  for (int begin_cp = 0; begin_cp < lattice->size(); ++begin_cp) {
    const int begin_g = cp_to_grapheme[begin_cp];
    for (const G2PNode* node : lattice->begin_nodes(begin_cp)) {
      if (!lattice->IsNodeAllowed(node)) continue;
      const int end_cp = node->end();
      const int end_g = cp_to_grapheme[end_cp];

      FeatureAdder fa(fa_buf, *node->feature_vector,
                      debug ? node->debug_feature_vector : nullptr,
                      feature_indexer, include_all_in_debug);

      const absl::string_view romaji = node->romaji();

      // Grapheme surface for this span.
      const absl::string_view g =
          text.utf8_slice(grapheme_to_cp[begin_g], grapheme_to_cp[end_g]);

      gr.clear();
      absl::StrAppend(&gr, g, "|", romaji);
      name.clear();
      const int syllable_count = EstimateSyllableCount(text.str());
      if (syllable_count >= 6) {
        absl::StrAppend(&name, "GR+SYL_LEN[6+]");
      } else {
        const char syl_count_char = '0' + syllable_count;
        absl::StrAppend(&name, "GR+SYL_LEN[",
                        absl::string_view(&syl_count_char, 1), "]");
      }
      fa.Add(name, gr);

      const int kLeftContextSize = 4;
      const int kRightContextSize = 5;
      constexpr int kMaxWindowSize =
          std::max(kLeftContextSize, kRightContextSize) + 1;

      std::array<absl::string_view, kLeftContextSize + 1> left_graphemes{};
      const int left_graphemes_size = std::min(kLeftContextSize, begin_g);
      for (int i = 1; i <= left_graphemes_size; ++i) {
        left_graphemes[i] =
            GetLeftGraphemes(text, i, grapheme_to_cp, begin_cp, begin_g);
      }
      std::array<absl::string_view, kRightContextSize + 1> right_graphemes{};
      const int right_graphemes_size =
          std::min(kRightContextSize, num_graphemes - end_g);
      for (int i = 1; i <= right_graphemes_size; ++i) {
        right_graphemes[i] =
            GetRightGraphemes(text, i, grapheme_to_cp, end_cp, end_g);
      }

      for (int i = 0; i <= left_graphemes_size; ++i) {
        for (int j = 0; j <= right_graphemes_size; ++j) {
          if (i + j > kMaxWindowSize) break;
          const bool is_begin = i == left_graphemes_size;
          const bool is_end = j == right_graphemes_size;
          if ((is_begin || is_end) && (i + j > 4)) break;
          if (i == 2 && j == 2) continue;
          SetFeatureNameForSlice(name, 'G', -i, j);
          val.clear();
          absl::StrAppend(&val, left_graphemes[i], "[", gr, "]",
                          right_graphemes[j]);
          fa.Add(name, val);

          if (is_begin) {
            name2.clear();
            absl::StrAppend(&name2, "^", name);
            fa.Add(name2, val);
          }
          if (is_end) {
            name += '$';
            fa.Add(name, val);
          }
        }
      }
      for (const int i : {2}) {
        if (i < 0 && begin_g + i < 0) continue;
        if (i > 0 && end_g + i > num_graphemes) continue;
        SetFeatureNameForPos(name, 'G', i);
        val.clear();
        absl::StrAppend(
            &val,
            ClusterAt(grapheme_clusters, i < 0 ? begin_g + i : end_g + (i - 1)),
            "/", gr);
        fa.Add(name, val);
      }

      // Phonological class features.
      // Each grapheme cluster is classified as vowel (V), consonant (C),
      // or other (X). These capture onset/nucleus/coda context.
      constexpr int kMaxLeftPhonContext = 2;
      constexpr int kMaxRightPhonContext = 4;
      constexpr int kMaxPhonWindowSize = 5;
      const absl::string_view phon_classes_before =
          absl::string_view(phon_classes).substr(0, begin_g);
      const absl::string_view phon_classes_after =
          absl::string_view(phon_classes).substr(end_g);
      for (int i = 0; i <= std::min(left_graphemes_size, kMaxLeftPhonContext);
           ++i) {
        for (int j = 0;
             j <= std::min(right_graphemes_size, kMaxRightPhonContext); ++j) {
          if (i + j > kMaxPhonWindowSize) break;
          const bool is_begin = i == left_graphemes_size;
          const bool is_end = j == right_graphemes_size;
          if ((is_begin || is_end) && (i + j > 4)) break;
          if (i == 0 && j == 0) continue;
          SetFeatureNameForSlice(name, 'C', -i, j);
          val.clear();
          absl::StrAppend(&val,
                          phon_classes_before.substr(std::max(0, begin_g - i)),
                          "[", gr, "]",
                          phon_classes_after.substr(
                              0, std::min<int>(phon_classes_after.size(), j)));
          fa.Add(name, val);

          if (is_begin) {
            name2.clear();
            absl::StrAppend(&name2, "^", name);
            fa.Add(name2, val);
          }
          if (is_end) {
            name += '$';
            fa.Add(name, val);
          }
        }
      }
      for (const int i : {-2}) {
        if (i < 0 && begin_g + i < 0) continue;
        if (i > 0 && end_g + i > num_graphemes) continue;
        SetFeatureNameForPos(name, 'C', i);
        val.clear();
        absl::StrAppend(&val,
                        i < 0 ? (begin_g + i >= 0 ? phon_classes_before.substr(
                                                        begin_g + i, 1)
                                                  : "")
                              : (i <= phon_classes_after.size()
                                     ? phon_classes_after.substr(i - 1, 1)
                                     : ""),
                        "/", gr);
        fa.Add(name, val);
      }

      // Context grapheme clusters.
      const absl::string_view gr1 = ClusterAt(grapheme_clusters, end_g);
      const absl::string_view gr2 = ClusterAt(grapheme_clusters, end_g + 1);
      if (IsLatinVowel(g) && !gr1.empty() && gr1 == gr2 &&
          IsLatinConsonant(gr1)) {
        fa.Add("GR+V_DBL_C", gr);
      }

      // Non-adjacent Vowel Context
      absl::string_view current_v;
      for (int i = begin_g; i < end_g; ++i) {
        if (!IsLatinVowel(grapheme_clusters[i])) continue;
        current_v = grapheme_clusters[i];
        break;  // Take first vowel in span
      }

      if (!current_v.empty()) {
        absl::string_view prev_v;
        for (int i = begin_g - 1; i >= std::max(0, begin_g - 5); --i) {
          if (!IsLatinVowel(grapheme_clusters[i])) continue;
          prev_v = grapheme_clusters[i];
          break;
        }
        fa.Add("V_L", prev_v, current_v);

        absl::string_view next_v;
        for (int i = end_g; i < std::min(end_g + 5, num_graphemes); ++i) {
          if (!IsLatinVowel(grapheme_clusters[i])) continue;
          next_v = grapheme_clusters[i];
          break;
        }

        fa.Add("V_R", current_v, next_v);
        fa.Add("V_LR", prev_v, current_v, next_v);
      }

      r_shape.clear();
      GetRomajiShape(romaji, r_shape);
      fa.Add("R_SHAPE", r_shape);

      env.clear();
      absl::StrAppend(&env,
                      phon_classes_before.substr(std::max(0, begin_g - 1)), "[",
                      PhonClass(g), "]",
                      phon_classes_after.substr(
                          0, std::min<int>(phon_classes_after.size(), 2)));
      // Romaji-structure features crossed with source environment.
      fa.Add("R_SHAPE+ENV", r_shape, env);
    }
  }
}
}  // namespace mecari::foreign_to_kana
