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

#include "mecari/semiotic/url_matcher.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/inlined_vector.h"
#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/strings/strip.h"
#include "marisa/agent.h"
#include "marisa/trie.h"
#include "mecari/semiotic/confident_tlds_trie_bin_embedded.h"
#include "mecari/text.h"
#include "subako_nlp/text_matchers/text_matchers.h"
#include "subako_nlp/text_matchers/text_matchers_unicode.h"
#include "unicode/uchar.h"

namespace mecari {

namespace {

using ::subako_nlp::text_matchers::AnyOf;
using ::subako_nlp::text_matchers::CodePointIs;
using ::subako_nlp::text_matchers::Eq;
using ::subako_nlp::text_matchers::InclusiveRange;
using ::subako_nlp::text_matchers::IsAsciiDigit;
using ::subako_nlp::text_matchers::IsAsciiXDigit;
using ::subako_nlp::text_matchers::MatchFrom;
using ::subako_nlp::text_matchers::MatchResult;
using ::subako_nlp::text_matchers::Not;
using ::subako_nlp::text_matchers::Opt;
using ::subako_nlp::text_matchers::Peek;
using ::subako_nlp::text_matchers::Repeat;
using ::subako_nlp::text_matchers::RepeatN;
using ::subako_nlp::text_matchers::Seq;

const marisa::Trie& ConfidentTlds() {
  static const auto* const kTrie = []() {
    auto* trie = new marisa::Trie();
    const auto* toc = confident_tlds_trie_bin_embedded_create();
    trie->map(toc[0].data, toc[0].size);
    return trie;
  }();
  return *kTrie;
}

using ConsumeFn = bool (*)(absl::string_view*);
using MatchFn = MatchResult (*)(const Text&, std::size_t);

template <MatchFn match_fn, UrlSpan::Type type>
struct CaptureT {
  static constexpr auto kMatchFn = match_fn;
  static constexpr auto kType = type;
};

template <ConsumeFn consume_fn>
MatchResult AsMatchFn(const Text& text, std::size_t begin) {
  absl::string_view slice = text.utf8_slice(begin);
  if (!consume_fn(&slice)) return {-1};
  return {static_cast<int>(
      text.utf8_to_code_point_index(slice.data() - text.str().data()))};
}

bool ConsumeScheme(absl::string_view* slice) {
  constexpr std::size_t kMaxProtocolLen = 12;
  absl::string_view rest = *slice;
  while (!rest.empty() && absl::ascii_isalpha(rest[0])) rest.remove_prefix(1);
  if (rest.empty() || (rest.data() - slice->data()) > kMaxProtocolLen ||
      !absl::ConsumePrefix(&rest, "://")) {
    return false;
  }
  *slice = rest;
  return true;
}

using CaptureScheme = CaptureT<AsMatchFn<ConsumeScheme>, UrlSpan::URL_SCHEME>;

bool ConsumeUser(absl::string_view* slice) {
  const std::size_t at_pos = slice->find('@');
  if (at_pos == 0 || at_pos == absl::string_view::npos) return false;
  if (!absl::ascii_isalnum((*slice)[0])) return false;
  if (at_pos > 2) {
    if (!absl::c_all_of(slice->substr(1, at_pos - 2), [](const char c) {
          return absl::ascii_isalnum(c) || c == '_' || c == '-' || c == '.' ||
                 c == '+' || c == '~';
        }))
      return false;
  }
  if (at_pos > 1) {
    const char c = (*slice)[at_pos - 1];
    if (!(absl::ascii_isalnum(c) || c == '_' || c == '-')) return false;
  }
  slice->remove_prefix(at_pos + 1);
  return true;
}

using CaptureUser = CaptureT<AsMatchFn<ConsumeUser>, UrlSpan::URL_USER>;

MatchResult MatchIpAddr(const Text& text, std::size_t begin) {
  static const auto kIpV4Segment =
      AnyOf(Seq(Eq('1'), IsAsciiDigit, Opt(IsAsciiDigit)),
            Seq(Eq('2'), AnyOf(Seq(InclusiveRange(U'0', U'4'), IsAsciiDigit),
                               Seq(Eq('5'), InclusiveRange(U'0', U'4')))),
            Seq(IsAsciiDigit, Opt(IsAsciiDigit)));
  static const auto kIpV4Matcher =
      Seq(RepeatN(3, Seq(kIpV4Segment, Eq('.'))), kIpV4Segment,
          Peek(Not(AnyOf(IsAsciiDigit, Seq(Eq('.'), IsAsciiDigit)))));

  static const auto kIpV6Segment = Repeat(1, 4, IsAsciiXDigit);
  static const auto kIpV6RightContext =
      Not(Seq(Eq(':'), AnyOf(IsAsciiXDigit, Eq(':'))));
  static const auto kIpV6Full = Seq(RepeatN(7, Seq(kIpV6Segment, Eq(':'))),
                                    kIpV6Segment, Peek(kIpV6RightContext));

  static const auto kIpAddrMatcher = AnyOf(kIpV4Matcher, kIpV6Full);

  const auto full_ip_match = MatchFrom(text, begin, kIpAddrMatcher);
  if (full_ip_match.ok()) return full_ip_match;
  int max_next = full_ip_match.next_pos();

  // Shorthand allows us to replace a single sequence of zero segments with a ::
  static const auto kIpV6ShorthandLeadingDots =
      Seq(Eq("::"),
          Opt(Seq(Repeat(0, 7, Seq(kIpV6Segment, Eq(':'))), kIpV6Segment)),
          Peek(kIpV6RightContext));
  if (const auto match = MatchFrom(text, begin, kIpV6ShorthandLeadingDots);
      match.ok()) {
    return match;
  }

  // Non-leading "::". First, match up to the "::":
  static const auto kIpV6ShorthandLeft =
      Seq(Repeat(1, 6, Seq(kIpV6Segment, Eq(':'), Peek(Not(Eq(':'))))),
          kIpV6Segment, Eq("::"));
  const auto left_match = MatchFrom(text, begin, kIpV6ShorthandLeft);
  if (!left_match.ok()) {
    return MatchResult{std::max(max_next, left_match.next_pos())}.negate();
  }

  // Match the rest.
  const std::size_t num_colons =
      absl::c_count(text.utf8_slice(begin, left_match.pos), ':');
  const auto right_match =
      MatchFrom(text, left_match.pos,
                Seq(Opt(Seq(Repeat(0, num_colons < 7 ? 7 - num_colons : 0,
                                   Seq(kIpV6Segment, Eq(':'))),
                            kIpV6Segment)),
                    Peek(kIpV6RightContext)));
  if (right_match.ok()) return right_match;
  return MatchResult{std::max(max_next, right_match.next_pos())}.negate();
}

using CaptureIpAddr = CaptureT<MatchIpAddr, UrlSpan::URL_IP>;

MatchResult MatchMacAddr(const Text& text, std::size_t begin) {
  static const auto kMacAddrMatcher = Seq(
      RepeatN(5, Seq(IsAsciiXDigit, IsAsciiXDigit, AnyOf(Eq('-'), Eq(':')))),
      IsAsciiXDigit, IsAsciiXDigit);
  return MatchFrom(text, begin, kMacAddrMatcher);
}

using CaptureMacAddr = CaptureT<MatchMacAddr, UrlSpan::URL_MAC>;

bool ConsumePort(absl::string_view* slice) {
  if (slice->empty() || (*slice)[0] != ':') return false;
  const std::size_t len = slice->size();
  std::size_t pos = 1;
  if (pos >= len || !absl::ascii_isdigit((*slice)[pos++])) return false;

  // Maximum of 5 digits
  const std::size_t max_pos = std::min(len, pos + 4);
  for (; pos < max_pos; ++pos)
    if (!absl::ascii_isdigit((*slice)[pos])) break;

  if (pos < len && absl::ascii_isdigit((*slice)[pos])) return false;
  slice->remove_prefix(pos);
  return true;
}

using CapturePort = CaptureT<AsMatchFn<ConsumePort>, UrlSpan::URL_PORT>;

// See http://tools.ietf.org/html/rfc3986#section-2.1 for information on this
// set.
bool IsUrlChar(unsigned char c) {
  // Generated with this Ruby snippet:
  // (0..0x7f).map{|x| x.chr =~ /[a-zA-Z0-9_.~!*'();:@&=+$,\/?%#\[\]-]/ ? 1 : 0}
  static std::uint8_t kUrlChars[128] = {
      0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1,
      1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 1, 1,
      1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
      1, 1, 1, 1, 0, 1, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
      1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 0};
  if (c > 0x7f) return false;
  return kUrlChars[c] != 0;
}

// This is not strict, so it will match even malformed URLs.
// We allow all ASCII except the final dot.
bool ConsumePathQueryFragment(absl::string_view* slice) {
  if (slice->empty()) return false;

  const char c = (*slice)[0];
  if (c == '/' || c == '?' || c == '#')
    slice->remove_prefix(1);
  else
    return false;

  while (!slice->empty()) {
    const char c = slice->front();
    if (!IsUrlChar(c) ||
        (c == '.' && (slice->size() == 1 || !IsUrlChar((*slice)[1]))))
      break;
    slice->remove_prefix(1);
  }
  return true;
}

using CapturePathQueryFragment = CaptureT<AsMatchFn<ConsumePathQueryFragment>,
                                          UrlSpan::URL_PATH_QUERY_FRAGMENT>;

MatchResult MatchDomain(const Text& text, std::size_t begin) {
  static const auto kDomainPartMatcher = Plus(CodePointIs([](char32_t cp) {
    // Internationalized domain names might have non-ASCII letters.
    return u_hasBinaryProperty(cp, UCHAR_CASE_SENSITIVE) || cp == U'_' ||
           cp == U'-';
  }));

  const std::size_t len = text.size();
  MatchResult match, last_match{-1};
  while ((match = MatchFrom(text, begin, kDomainPartMatcher)).ok()) {
    last_match = match;
    if (match.pos == len || text.code_point(match.pos) != U'.') break;
    begin = match.pos + 1;
  }
  return last_match;
}

using CaptureDomain = CaptureT<MatchDomain, UrlSpan::URL_DOMAIN>;

struct CaptureResult {
  absl::InlinedVector<UrlSpan, 6> matches;
  std::size_t next_pos;
};

template <typename Capture>
bool Try(const Text& text, std::size_t* begin, CaptureResult* result) {
  const auto match = Capture::kMatchFn(text, *begin);
  if (!match.ok()) return false;
  result->matches.push_back(UrlSpan(Capture::kType, *begin, match.pos));
  result->next_pos = match.pos;
  *begin = match.pos;
  return true;
}

template <typename Capture>
bool Require(const Text& text, std::size_t* begin, CaptureResult* result) {
  const auto match = Capture::kMatchFn(text, *begin);
  if (!match.ok()) {
    result->next_pos = match.next_pos();
    return false;
  }
  result->matches.push_back(UrlSpan(Capture::kType, *begin, match.pos));
  result->next_pos = match.pos;
  *begin = match.pos;
  return true;
}

template <typename... Capture>
bool RequireAny(const Text& text, std::size_t* begin, CaptureResult* result) {
  std::size_t max_next = *begin;
  const bool matched =
      ((Require<Capture>(text, begin, result) ||
        (void(max_next = std::max(max_next, result->next_pos)), false)) ||
       ...);
  if (!matched) result->next_pos = max_next;
  return matched;
}

CaptureResult MatchUrlWithScheme(const Text& text, std::size_t begin) {
  CaptureResult result;
  if (!Require<CaptureScheme>(text, &begin, &result)) return result;
  Try<CaptureUser>(text, &begin, &result);
  if (!RequireAny<CaptureDomain, CaptureIpAddr, CaptureMacAddr>(text, &begin,
                                                                &result))
    return result;
  Try<CapturePort>(text, &begin, &result);
  Try<CapturePathQueryFragment>(text, &begin, &result);
  return result;
}

CaptureResult MatchUrlWithoutScheme(const Text& text, std::size_t begin) {
  CaptureResult result;
  Try<CaptureUser>(text, &begin, &result);
  if (Require<CaptureDomain>(text, &begin, &result)) {
    // Check that the last part of the domain is a likely TLD.
    const absl::string_view domain =
        text.utf8_slice(result.matches.back().begin, result.matches.back().end);
    const auto dot_pos = domain.rfind('.');
    if (dot_pos == absl::string_view::npos) return {};
    const absl::string_view tld = domain.substr(dot_pos + 1);
    marisa::Agent agent;
    agent.set_query(tld.data(), tld.size());
    if (!ConfidentTlds().lookup(agent)) {
      result.matches.clear();
      return result;
    }
  } else if (!RequireAny<CaptureIpAddr, CaptureMacAddr>(text, &begin,
                                                        &result)) {
    return result;
  }

  Try<CapturePort>(text, &begin, &result);
  Try<CapturePathQueryFragment>(text, &begin, &result);
  return result;
}

CaptureResult MatchUrl(const Text& text, std::size_t begin) {
  auto result = MatchUrlWithScheme(text, begin);
  const std::size_t next_pos = result.next_pos;
  if (result.matches.empty()) {
    result = MatchUrlWithoutScheme(text, begin);
    if (result.matches.empty())
      result.next_pos = std::max(next_pos, result.next_pos);
  }
  if (!result.matches.empty()) {
    result.next_pos = std::min(result.matches.back().end, result.next_pos);
  }
  return result;
}

}  // namespace

absl::string_view UrlSpanTypeString(const UrlSpan::Type type) {
  // clang-format off
  switch (type) {
    case UrlSpan::NONE: return "NONE";
    case UrlSpan::URL_SCHEME: return "URL_SCHEME";
    case UrlSpan::URL_USER: return "URL_USER";
    case UrlSpan::URL_DOMAIN: return "URL_DOMAIN";
    case UrlSpan::URL_IP: return "URL_IP";
    case UrlSpan::URL_MAC: return "URL_MAC";
    case UrlSpan::URL_PORT: return "URL_PORT";
    case UrlSpan::URL_PATH_QUERY_FRAGMENT: return "URL_PATH_QUERY_FRAGMENT";
  }
  // clang-format on
}

std::string UrlSpan::DebugString(const Text& text) const {
  return absl::StrCat(UrlSpanTypeString(type), "(", text.utf8_slice(begin, end),
                      ")");
}

std::vector<UrlSpan> FindUrls(const Text& text) {
  std::vector<UrlSpan> result;
  const std::size_t len = text.size();
  std::size_t pos = 0;
  while (pos < len) {
    if (const char c = text.utf8_code_point(pos)[0];
        !absl::ascii_isalnum(c) && c != ':') {
      ++pos;
      continue;
    }
    auto match = MatchUrl(text, pos);
    if (!match.matches.empty()) {
      absl::c_move(match.matches, std::back_inserter(result));
    }
    if (match.next_pos > pos) {
      pos = match.next_pos;
    } else {
      do {
        ++pos;
      } while (pos < len && absl::ascii_isalnum(text.utf8_code_point(pos)[0]));
    }
  }
  return result;
}

}  // namespace mecari
