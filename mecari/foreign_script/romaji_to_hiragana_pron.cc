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

#include "mecari/foreign_script/romaji_to_hiragana_pron.h"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include "absl/base/attributes.h"
#include "absl/container/inlined_vector.h"
#include "absl/strings/ascii.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"

namespace mecari {
namespace {

// Mora group
enum class MGrp { VOWEL = 0, K, G, S, Z, T, D, N, H, B, P, M, R };

// Vowel within a mora group
enum class Vowel { A = 0, I, U, E, O };
constexpr std::size_t kNumVowels = 5;

constexpr std::size_t kMoraSize = 3;

absl::string_view Mora(MGrp group, Vowel vowel) {
  static const char kHiraganaData[] =
      "あいうえお"   // MGrp::VOWEL
      "かきくけこ"   // MGrp::K
      "がぎぐげご"   // MGrp::G
      "さしすせそ"   // MGrp::S
      "ざじずぜぞ"   // MGrp::Z
      "たちつてと"   // MGrp::T
      "だぢづでど"   // MGrp::D
      "なにぬねの"   // MGrp::N
      "はひふへほ"   // MGrp::H
      "ばびぶべぼ"   // MGrp::B
      "ぱぴぷぺぽ"   // MGrp::P
      "まみむめも"   // MGrp::M
      "らりるれろ";  // MGrp::R
  return absl::string_view(
      &kHiraganaData[kMoraSize * (kNumVowels * static_cast<std::size_t>(group) +
                                  static_cast<std::size_t>(vowel))],
      kMoraSize);
}

enum class Small { A = 0, I, U, E, O, YA, YU, YO };

absl::string_view SmallStr(Small s) {
  static const char kSmallData[] = "ぁぃぅぇぉゃゅょ";
  return absl::string_view(&kSmallData[static_cast<std::size_t>(s) * kMoraSize],
                           kMoraSize);
}

Small ToSmall(Vowel vowel) { return static_cast<Small>(vowel); }

Small ToSmallYoon(Vowel vowel) {
  // clang-format off
  switch (vowel) {
    case Vowel::A: return Small::YA;
    case Vowel::U: return Small::YU;
    case Vowel::O: return Small::YO;
    default: return static_cast<Small>(vowel);
  }
  // clang-format on
}

struct LetterProps {
  struct MGrpAndVowel {
    MGrp group = MGrp::VOWEL;
    Vowel vowel = Vowel::I;
    bool has_value() const { return group != MGrp::VOWEL; }
  } ABSL_ATTRIBUTE_PACKED;

  // A repetition of this letter geminates (っ), e.g. "bb" in Abba → あっば.
  bool gmn = false;

  // A consonant before which "おー" can be written as "oh" (ō).
  bool oh = false;

  // Pronounce as this consonant group when followed by a vowel (see `Mora`).
  MGrpAndVowel v;

  // If true, uses small kana for the vowel, except `v.vowel`.
  // E.g. fa ふぁ, but fu ふ.
  bool v_small = false;

  // If true, uses yoon with small kana, e.g. ju じゅ.
  bool v_yoon = false;

  // Pronounce as this mora + small kana when followed by y[aiueo].
  MGrpAndVowel y;

  // If true, pronounce y-suffix as ゃぃゅぇょ (ぁぃぅぇぉ otherwise).
  bool y_yoon = true;

  // Romanized as this mora + small kana when followed by h[aiueo].
  // Uses small kana yoon (ゃぃゅぇょ) except for `h.vowel`.
  MGrpAndVowel h;

  // Romanized as this mora + small kana when followed by h[aiueo].
  // Always uses non-yoon small kana (ぁぃぅぇぉ).
  MGrpAndVowel w;
} ABSL_ATTRIBUTE_PACKED;

// ASCII letter property table used during conversion.
static const LetterProps kProps[] = {
    /*a*/ LetterProps{},
    /*b*/ {.gmn = true, .oh = true, .v = {MGrp::B}, .y = {MGrp::B}},
    /*c*/
    {.gmn = true, .oh = true, .v = {MGrp::K}, .y = {MGrp::T}, .h = {MGrp::T}},
    /*d*/
    {.gmn = true,
     .oh = true,
     .v = {MGrp::D},
     .y = {MGrp::D},
     .h = {MGrp::D, Vowel::E},
     .w = {MGrp::D, Vowel::O}},
    /*e*/ {},
    /*f*/
    {.gmn = true,
     .oh = true,
     .v = {MGrp::H, Vowel::U},
     .v_small = true,
     .y = {MGrp::H, Vowel::U}},
    /*g*/
    {.gmn = true,
     .oh = true,
     .v = {MGrp::G},
     .y = {MGrp::G},
     .w = {MGrp::G, Vowel::U}},
    /*h*/ {.gmn = true, .oh = true, .v = {MGrp::H}, .y = {MGrp::H}},
    /*i*/ {},
    /*j*/
    {.gmn = true,
     .oh = true,
     .v = {MGrp::Z},
     .v_small = true,
     .v_yoon = true,
     .y = {MGrp::Z}},
    /*k*/
    {.gmn = true,
     .oh = true,
     .v = {MGrp::K},
     .y = {MGrp::K},
     .w = {MGrp::K, Vowel::U}},
    /*l*/ {.oh = true, .v = {MGrp::R}, .y = {MGrp::R}},
    /*m*/ {.gmn = true, .oh = true, .v = {MGrp::M}, .y = {MGrp::M}},
    /*n (special: n by itself)*/ {.oh = true, .v = {MGrp::N}, .y = {MGrp::N}},
    /*o*/ {},
    /*p*/ {.gmn = true, .oh = true, .v = {MGrp::P}, .y = {MGrp::P}},
    /*q*/
    {.oh = true,
     .v = {MGrp::K, Vowel::U},
     .v_small = true,
     .y = {MGrp::K, Vowel::U},
     .w = {MGrp::K, Vowel::U}},
    /*r*/ {.oh = true, .v = {MGrp::R}, .y = {MGrp::R}},
    /*s*/
    {.gmn = true,
     .oh = true,
     .v = {MGrp::S},
     .y = {MGrp::S},
     .h = {MGrp::S},
     .w = {MGrp::S, Vowel::U}},
    /*t (special: ts[aiueo])*/
    {.gmn = true,
     .oh = true,
     .v = {MGrp::T},
     .y = {MGrp::T},
     .h = {MGrp::T, Vowel::E},
     .w = {MGrp::T, Vowel::O}},
    /*u*/ {},
    /*v (special)*/ {.gmn = true, .oh = true},
    /*w (special)*/ {.gmn = true, .oh = true},
    /*x*/ {},
    /*y (special)*/ {},
    /*z*/ {.gmn = true, .oh = true, .v = {MGrp::Z}, .y = {MGrp::Z}},
};

const LetterProps& GetProps(char c) {
  static const auto* const kDefault = new LetterProps{};
  return c < 'a' || c > 'z' ? *kDefault : kProps[c - 'a'];
}

class RemainingInput {
 public:
  RemainingInput(const char* input_start, absl::string_view rest)
      : input_start_(input_start), rest_(rest) {
    set_cur();
  }

  char peek() const { return cur_; }
  char peek(std::size_t n) const {
    return rest_.size() >= n ? absl::ascii_tolower(rest_[n - 1]) : '\0';
  }

  bool at_input_start() const { return input_start_ == rest_.data(); }

  char consume() {
    const char result = cur_;
    if (rest_.empty()) return '\0';
    skip(1);
    return result;
  }

  void skip(std::size_t n = 1) {
    rest_.remove_prefix(n);
    set_cur();
  }

  bool empty() const { return rest_.empty(); }

 private:
  void set_cur() {
    cur_ = rest_.empty() ? '\0' : absl::ascii_tolower(rest_[0]);
  }

  const char* input_start_;
  absl::string_view rest_;
  char cur_;
};

struct ParsedVowel {
  Vowel value;
  bool elongated = false;
};

class Converter {
 public:
  explicit Converter(absl::string_view input,
                     RomajiToHiraganaPronOptions options)
      : rest_(input.data(), input), options_(options) {}

  std::optional<std::string> Convert() {
    while (Step()) {
    }
    if (!finished()) return std::nullopt;
    return result();
  }

 private:
  bool Step() {
    auto r = rest_;
    // 3 identical consecutive chars => not romaji.
    if (r.peek() == r.peek(2) && r.peek() == r.peek(3)) return false;

    if (const auto p = ConsumeVowel(r); p.has_value()) {
      emit(p->value, p->elongated);
      return true;
    }

    const char c = r.consume();
    const auto props = GetProps(c);

    // Parse a geminate, such as "bb" in "Abba".
    if ((props.gmn || (c == 'r' && options_.allow_r_gemination)) &&
        r.peek() == c) {
      geminate_next_ = true;
      rest_ = r;
      return true;
    }

    // General cases:
    if (props.v.has_value()) {
      // Consonant + vowel.
      if (auto p = ConsumeVowel(r); p.has_value()) {
        if (!props.v_small || p->value == props.v.vowel) {
          emit(props.v.group, p->value, p->elongated);
        } else {
          emit(props.v.group, props.v.vowel,
               props.v_yoon ? ToSmallYoon(p->value) : ToSmall(p->value),
               p->elongated);
        }
        return true;
      }
    }
    if (props.y.has_value()) {
      // Consonant + y + vowel.
      if (auto p = ConsumeVowelAfter('y', r); p.has_value()) {
        emit(props.y.group, props.y.vowel,
             props.y_yoon ? ToSmallYoon(p->value) : ToSmall(p->value),
             p->elongated);
        return true;
      }
    }
    if (props.h.has_value()) {
      // Consonant + h + vowel.
      if (auto p = ConsumeVowelAfter('h', r); p.has_value()) {
        if (p->value == props.h.vowel) {
          emit(props.h.group, props.h.vowel, p->elongated);
        } else {
          emit(props.h.group, props.h.vowel, ToSmallYoon(p->value),
               p->elongated);
        }
        return true;
      }
    }
    if (props.w.has_value() || (c == 'z' && options_.support_zwi)) {
      // Consonant + w + vowel.
      if (auto p = ConsumeVowelAfter('w', r); p.has_value()) {
        if (c == 'z' && options_.support_zwi) {
          emit(MGrp::Z, Vowel::U, ToSmall(p->value), p->elongated);
        } else {
          emit(props.w.group, props.w.vowel, ToSmall(p->value), p->elongated);
        }
        return true;
      }
    }

    // Special cases:
    switch (c) {
      case 'n':
        emit("ん");
        rest_ = r;
        return true;
      case 't': {
        if (auto p = ConsumeVowelAfter('s', r); p.has_value()) {
          if (p->value == Vowel::U) {
            emit(MGrp::T, Vowel::U, p->elongated);
          } else {
            emit(MGrp::T, Vowel::U, ToSmall(p->value), p->elongated);
          }
          return true;
        }
        return false;
      }
      case 'y': {
        if (auto result = ParseVowel(r); result.has_value()) {
          const auto& [p, rest] = *result;
          // clang-format off
          switch (p.value) {
            case Vowel::A: emit("や", p.elongated); break;
            case Vowel::U: emit("ゆ", p.elongated); break;
            case Vowel::O: emit("よ", p.elongated); break;
            case Vowel::E: emit("いぇ", p.elongated); break;
            case Vowel::I: return false;
          }
          // clang-format on
          rest_ = rest;
          return true;
        }
        return false;
      }
      case 'v': {
        if (auto p = ConsumeVowel(r); p.has_value()) {
          emit_geminatable("ゔ");
          if (p->value != Vowel::U) emit(ToSmall(p->value));
          if (p->elongated) elongate();
        } else if (auto p = ConsumeVowelAfter('y', r); p.has_value()) {
          emit_geminatable("ゔ");
          emit(ToSmallYoon(p->value), p->elongated);
        } else {
          return false;
        }
        return true;
      }
      case 'x': {
        if (options_.support_x_small_vowels) {
          if (r.peek() == 'y') {
            RemainingInput r_y = r;
            r_y.skip();
            if (auto p = ConsumeVowel(r_y); p.has_value()) {
              emit(ToSmallYoon(p->value));
              if (p->elongated) elongate();
              return true;
            }
          }
          if (auto p = ConsumeVowel(r); p.has_value()) {
            emit(ToSmall(p->value));
            if (p->elongated) elongate();
            return true;
          }
          return false;
        }
        return false;
      }
      case 'w': {
        if (auto p = ConsumeVowel(r); p.has_value()) {
          // clang-format off
          switch (p->value) {
            case Vowel::A: emit("わ", p->elongated); break;
            case Vowel::I: emit("うぃ", p->elongated); break;
            case Vowel::U: emit("う", p->elongated); break;
            case Vowel::E: emit("うぇ", p->elongated); break;
            case Vowel::O: emit("を", p->elongated); break;
          }
          // clang-format on
          return true;
        }
        return false;
      }
      default:
        return false;
    }
    return false;
  }

  // Parses a vowel with optional elongation, such as "oo", "ū".
  std::optional<std::pair<ParsedVowel, RemainingInput>> ParseVowel(
      RemainingInput r) {
    const bool is_initial = r.at_input_start();
    const char c = r.consume();
    const auto result = [&r](Vowel vowel, bool elongated) {
      if (elongated) r.skip();
      return std::make_pair(ParsedVowel{vowel, elongated}, r);
    };
    const auto should_elongate = [&r, is_initial, c, this]() -> bool {
      if (r.peek() != c) return false;
      const bool is_final = (r.peek(2) == '\0');
      switch (options_.double_vowel_elongation) {
        case DoubleVowelElongation::kAll:
          return true;
        case DoubleVowelElongation::kNone:
          return false;
        case DoubleVowelElongation::kFinalAndInitialOnly:
          return is_initial || is_final;
      }
    };
    // clang-format off
    switch (c) {
      case 'a': return result(Vowel::A, should_elongate());
      case 'i': return result(Vowel::I, should_elongate());
      case 'u': return result(Vowel::U, should_elongate());
      case 'e': return result(Vowel::E, should_elongate());
      case 'o':
        return result(
            Vowel::O,
            should_elongate() ||
                (options_.support_oh_elongation && r.peek() == 'h' &&
                 (r.peek(2) == '\0' || GetProps(r.peek(2)).oh)));
      // "ÂâÎîÛûÊêÔô"
      case '\xC3':
        switch (r.peek()) {
          case '\x82': case '\xA2': return result(Vowel::A, true);  // Ââ
          case '\x8E': case '\xAE': return result(Vowel::I, true);  // Îî
          case '\x9B': case '\xBB': return result(Vowel::U, true);  // Ûû
          case '\x8A': case '\xAA': return result(Vowel::E, true);  // Êê
          case '\x94': case '\xB4': return result(Vowel::O, true);  // Ôô
          default: return std::nullopt;
        }
      // "ĀāĪīŪūĒēŌō"
      case '\xC4':
        switch (r.peek()) {
          case '\x80': case '\x81': return result(Vowel::A, true);  // Āā
          case '\x92': case '\x93': return result(Vowel::E, true);  // Ēē
          case '\xAA': case '\xAB': return result(Vowel::I, true);  // Īī
          default: return std::nullopt;
        }
      case '\xC5':
        switch (r.peek()) {
          case '\x8C': case '\x8D': return result(Vowel::O, true);  // Ōō
          case '\xAA': case '\xAB': return result(Vowel::U, true);  // Ūū
          default: return std::nullopt;
        }
      default: return std::nullopt;
    }
    // clang-format on
  }

  std::optional<ParsedVowel> ConsumeVowel(RemainingInput r) {
    auto result = ParseVowel(r);
    if (!result.has_value()) return std::nullopt;
    rest_ = result->second;
    return result->first;
  }

  std::optional<ParsedVowel> ConsumeVowelAfter(char c, RemainingInput r) {
    if (r.consume() != c) return std::nullopt;
    return ConsumeVowel(r);
  }

  void emit(Vowel vowel, bool elongated = false) {
    emit(Mora(MGrp::VOWEL, vowel), elongated);
  }

  void emit(Small yoon, bool elongated = false) {
    emit(SmallStr(yoon), elongated);
  }

  void emit(MGrp group, Vowel vowel, bool elongated = false) {
    emit_geminatable(Mora(group, vowel));
    if (elongated) elongate();
  }

  void emit(MGrp group, Vowel vowel, Small small, bool elongated = false) {
    emit(group, vowel);
    emit(small, elongated);
  }

  void emit_geminatable(absl::string_view s) {
    if (geminate_next_) {
      out_.push_back("っ");
      geminate_next_ = false;
    }
    emit(s);
  }

  void emit(absl::string_view s) { out_.push_back(s); }

  void emit(absl::string_view s, bool elongated) {
    emit(s);
    if (elongated) elongate();
  }

  void elongate() { emit("ー"); }

  bool finished() { return rest_.empty() && !geminate_next_; }
  std::string result() const { return absl::StrJoin(out_, ""); }

  RemainingInput rest_;
  RomajiToHiraganaPronOptions options_;
  absl::InlinedVector<absl::string_view, 32> out_;
  bool geminate_next_ = false;
};

}  // namespace

std::optional<std::string> RomajiToHiraganaPron(
    absl::string_view input, RomajiToHiraganaPronOptions options) {
  return Converter(input, options).Convert();
}

}  // namespace mecari
