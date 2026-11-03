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

#include <string>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/text.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::testing::ElementsAre;
using ::testing::IsEmpty;

std::vector<std::string> FindUrls(absl::string_view str) {
  const auto text = Text::FromUTF8(str).value();
  const auto results = ::mecari::FindUrls(text);
  std::vector<std::string> results_as_strings;
  results_as_strings.reserve(results.size());
  for (const auto& result : results)
    results_as_strings.push_back(result.DebugString(text));
  return results_as_strings;
}

TEST(UrlMatcherTest, SchemeConfidentTld) {
  EXPECT_THAT(FindUrls("https://google.com/"),
              ElementsAre("URL_SCHEME(https://)", "URL_DOMAIN(google.com)",
                          "URL_PATH_QUERY_FRAGMENT(/)"));
}

TEST(UrlMatcherTest, SchemeNonConfidentTld) {
  EXPECT_THAT(FindUrls("https://google.unk/"),
              ElementsAre("URL_SCHEME(https://)", "URL_DOMAIN(google.unk)",
                          "URL_PATH_QUERY_FRAGMENT(/)"));
}

TEST(UrlMatcherTest, SchemeNoTld) {
  EXPECT_THAT(FindUrls("http://google/"),
              ElementsAre("URL_SCHEME(http://)", "URL_DOMAIN(google)",
                          "URL_PATH_QUERY_FRAGMENT(/)"));
}

TEST(UrlMatcherTest, ConfidentTld) {
  EXPECT_THAT(FindUrls("google.com"), ElementsAre("URL_DOMAIN(google.com)"));
  EXPECT_THAT(FindUrls("GOOGLE.COM"), ElementsAre("URL_DOMAIN(GOOGLE.COM)"));
}

TEST(UrlMatcherTest, ConfidentTldPath) {
  EXPECT_THAT(
      FindUrls("google.com/ncr"),
      ElementsAre("URL_DOMAIN(google.com)", "URL_PATH_QUERY_FRAGMENT(/ncr)"));
}

TEST(UrlMatcherTest, ConfidentTldTrailingDot) {
  EXPECT_THAT(FindUrls("google.com."), ElementsAre("URL_DOMAIN(google.com)"));
}

TEST(UrlMatcherTest, ConfidentTldPathTrailingDot) {
  EXPECT_THAT(
      FindUrls("google.com/ncr."),
      ElementsAre("URL_DOMAIN(google.com)", "URL_PATH_QUERY_FRAGMENT(/ncr)"));
}

TEST(UrlMatcherTest, NoSchemeNonConfidentTld) {
  EXPECT_THAT(FindUrls("google.unk"), IsEmpty());
}

TEST(UrlMatcherTest, MultipleTest) {
  EXPECT_THAT(FindUrls("Some URLs: google.com https://google.co.jp/?hello=1"),
              ElementsAre("URL_DOMAIN(google.com)", "URL_SCHEME(https://)",
                          "URL_DOMAIN(google.co.jp)",
                          "URL_PATH_QUERY_FRAGMENT(/?hello=1)"));
}

TEST(UrlMatcherTest, User) {
  EXPECT_THAT(FindUrls("user@example.com"),
              ElementsAre("URL_USER(user@)", "URL_DOMAIN(example.com)"));
}

TEST(UrlMatcherTest, UserWithAlias) {
  EXPECT_THAT(FindUrls("user+alias@example.com"),
              ElementsAre("URL_USER(user+alias@)", "URL_DOMAIN(example.com)"));
}

TEST(UrlMatcherTest, PortThreeDigits) {
  EXPECT_THAT(FindUrls("google.com:443"),
              ElementsAre("URL_DOMAIN(google.com)", "URL_PORT(:443)"));
}

TEST(UrlMatcherTest, PortFiveDigits) {
  EXPECT_THAT(FindUrls("google.com:10000"),
              ElementsAre("URL_DOMAIN(google.com)", "URL_PORT(:10000)"));
}

TEST(UrlMatcherTest, NonPortSixDigits) {
  EXPECT_THAT(FindUrls("google.com:100000"),
              ElementsAre("URL_DOMAIN(google.com)"));
}

TEST(UrlMatcherTest, IpV4) {
  EXPECT_THAT(FindUrls("192.168.0.1"), ElementsAre("URL_IP(192.168.0.1)"));
}

TEST(UrlMatcherTest, NotIpV4) {
  EXPECT_THAT(FindUrls("192.168.0.1.100"), IsEmpty());
  EXPECT_THAT(FindUrls("192.168.0.1.100.1"), IsEmpty());
}

TEST(UrlMatcherTest, IpV6Full) {
  EXPECT_THAT(FindUrls("2001:0db8:85a3:0000:0000:8a2e:0370:7334"),
              ElementsAre("URL_IP(2001:0db8:85a3:0000:0000:8a2e:0370:7334)"));
}

TEST(UrlMatcherTest, IpV6Shorthand) {
  EXPECT_THAT(FindUrls("::"), ElementsAre("URL_IP(::)"));
  EXPECT_THAT(FindUrls("::1"), ElementsAre("URL_IP(::1)"));
  EXPECT_THAT(FindUrls("2a01:0fb8:3c4d:0015::122f:1a2b"),
              ElementsAre("URL_IP(2a01:0fb8:3c4d:0015::122f:1a2b)"));
  EXPECT_THAT(FindUrls("2a01:da8:3c4d:15:0:d224:3eee::"),
              ElementsAre("URL_IP(2a01:da8:3c4d:15:0:d224:3eee::)"));
}

TEST(UrlMatcherTest, NotIpV6) {
  EXPECT_THAT(FindUrls("2a01:0fb8:3c4d:0015::122f:1a2b:1a2b:1a2b"), IsEmpty());
  EXPECT_THAT(FindUrls("2a01:0fb8:3c4d:0015:122f:1a2b:1a2b:1a2b:1a2b"),
              IsEmpty());
}

TEST(UrlMatcherTest, MacAddr) {
  EXPECT_THAT(FindUrls("00:0a:85:9a:63:16"),
              ElementsAre("URL_MAC(00:0a:85:9a:63:16)"));
}

}  // namespace
}  // namespace mecari
