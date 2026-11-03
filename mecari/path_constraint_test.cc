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

#include "mecari/path_constraint.h"

#include <string>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "mecari/corpus.pb.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/span.h"
#include "mecari/testing/path_constraint_testing.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"

namespace mecari {
namespace {

using ::testing::IsEmpty;

struct MockSubNode {
  std::string pron_str;
  absl::string_view pron() const { return pron_str; }
};

struct MockNode {
  int begin_pos;
  int end_pos;
  std::vector<MockSubNode> subnodes;

  int begin() const { return begin_pos; }
  int end() const { return end_pos; }
};

TEST(PathConstraintTest, CompoundInitialTestCaseMatches) {
  // Input text: 東野宮
  // pron constraint: ひがしののみや (single COMPOUND token)
  // Token 1: 東野宮, begin: 0, end: 5 (compound)

  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("東野宮");
    t1->set_token_type(Token::COMPOUND);
    t1->add_pron_parts()->set_pron("ひがしののみや");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 5));

  ::mecari::SentencePathConstraint constraint(sentence, spans);

  // Path A: 東 (ひがし) -> 野宮 (ののみや)
  MockNode n1_a{0, 2, {MockSubNode{"ひがし"}}};
  MockNode n2_a{2, 5, {MockSubNode{"ののみや"}}};
  std::vector<const MockNode*> path_a{&n1_a, &n2_a};

  // Path B: 東 (ひがしの) -> 野宮 (のみや)
  MockNode n1_b{0, 2, {MockSubNode{"ひがしの"}}};
  MockNode n2_b{2, 5, {MockSubNode{"のみや"}}};
  std::vector<const MockNode*> path_b{&n1_b, &n2_b};

  // Path C: 東 (ひがし) -> 野宮 (のみや)
  MockNode n2_c{2, 5, {MockSubNode{"のみや"}}};
  std::vector<const MockNode*> path_c{&n1_a, &n2_c};

  // Path D: 東 (ひがしの) -> 野宮 (ののみや)
  MockNode n2_d{2, 5, {MockSubNode{"ののみや"}}};
  std::vector<const MockNode*> path_d{&n1_b, &n2_d};

  // Path A and Path B both produce "ひがしののみや", so they should match
  EXPECT_TRUE(MatchesPathConstraint(absl::MakeConstSpan(path_a), constraint));
  EXPECT_TRUE(MatchesPathConstraint(absl::MakeConstSpan(path_b), constraint));

  // Path C produces "ひがしのみや", and Path D produces "ひがしのののみや", so
  // they should not match
  EXPECT_FALSE(MatchesPathConstraint(absl::MakeConstSpan(path_c), constraint));
  EXPECT_FALSE(MatchesPathConstraint(absl::MakeConstSpan(path_d), constraint));
}

TEST(PathConstraintTest, BasicWildcardTest) {
  // Token 1: 4, constraint: *, begin: 0, end: 1
  // Token 2: 番, constraint: ばん, begin: 1, end: 2

  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("4");
    t1->add_pron_parts()->set_pron("*");

    auto* t2 = sentence.add_tokens();
    t2->set_surface("番");
    t2->add_pron_parts()->set_pron("ばん");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 1));
  spans.push_back(Span::Build(1, 1, 2));

  SentencePathConstraint constraint(sentence, spans);

  MockNode n1{0, 1, {MockSubNode{"よん"}}};
  MockNode n2{1, 2, {MockSubNode{"ばん"}}};
  std::vector<const MockNode*> path{&n1, &n2};
  EXPECT_TRUE(MatchesPathConstraint(absl::MakeConstSpan(path), constraint));
}

TEST(PathConstraintTest, SophisticatedWildcardTest) {
  // Token 1: Compound "東野宮", constraint: {"ひがし", "*", "*", "みや"},
  // begin: 0, end: 5
  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("東野宮");
    t1->set_token_type(Token::COMPOUND);
    t1->add_pron_parts()->set_pron("ひがし");
    t1->add_pron_parts()->set_pron("*");
    t1->add_pron_parts()->set_pron("*");
    t1->add_pron_parts()->set_pron("みや");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 5));

  SentencePathConstraint constraint(sentence, spans);

  // Path: 東 (ひがし) -> 野 (の) -> 宮の (のみや) -- mismatch count, should not
  // match
  MockNode n1{0, 2, {MockSubNode{"ひがし"}}};
  MockNode n2{2, 3, {MockSubNode{"の"}}};
  MockNode n3{3, 5, {MockSubNode{"ののみや"}}};
  std::vector<const MockNode*> path_fail{&n1, &n2, &n3};
  EXPECT_FALSE(
      MatchesPathConstraint(absl::MakeConstSpan(path_fail), constraint));

  // Path: 東 (ひがし) -> 野 (の) -> 宮 (の) -> 谷 (みや) -- matches double
  // wildcard
  MockNode n4{2, 3, {MockSubNode{"の"}}};
  MockNode n5{3, 4, {MockSubNode{"の"}}};
  MockNode n6{4, 5, {MockSubNode{"みや"}}};
  std::vector<const MockNode*> path_success{&n1, &n4, &n5, &n6};
  EXPECT_TRUE(
      MatchesPathConstraint(absl::MakeConstSpan(path_success), constraint));
}

TEST(PathConstraintTest, SpecialPronAndSilenceTest) {
  // Token 1: Compound with silences/empty: {"ひがし", "∅", "ののみや", "sil"},
  // begin: 0, end: 5
  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("東野宮");
    t1->set_token_type(Token::COMPOUND);
    t1->add_pron_parts()->set_pron("ひがし");
    t1->add_pron_parts()->set_pron("∅");
    t1->add_pron_parts()->set_pron("ののみや");
    t1->add_pron_parts()->set_pron("sil");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 5));

  SentencePathConstraint constraint(sentence, spans);

  // Path A: 東 (ひがし) -> 野宮 (ののみや) -- skipped empty node but contains
  // 0 silence nodes. Because "sil" requires 1 or more silence subnodes to
  // match JapaneseAnnotationPopulator, this correctly evaluates to false.
  MockNode n1{0, 2, {MockSubNode{"ひがし"}}};
  MockNode n2{2, 5, {MockSubNode{"ののみや"}}};
  std::vector<const MockNode*> path_a{&n1, &n2};
  EXPECT_FALSE(MatchesPathConstraint(absl::MakeConstSpan(path_a), constraint));

  // Path B: 東 (ひがし) -> empty_node (∅) -> 野宮 (ののみや) -> sil_node (sil)
  // -- explicit match, should match
  MockNode n_empty{2, 2, {MockSubNode{"∅"}}};
  MockNode n_sil{5, 5, {MockSubNode{"sil"}}};
  std::vector<const MockNode*> path_b{&n1, &n_empty, &n2, &n_sil};
  EXPECT_TRUE(MatchesPathConstraint(absl::MakeConstSpan(path_b), constraint));

  // Path C: same as Path B but n_sil has non-zero length from 5 to 6.
  MockNode n_sil_nonzero{5, 6, {MockSubNode{"sil"}}};
  std::vector<const MockNode*> path_c{&n1, &n_empty, &n2, &n_sil_nonzero};
  EXPECT_TRUE(MatchesPathConstraint(absl::MakeConstSpan(path_c), constraint));
}

TEST(PathConstraintTest, OneSubnodeToManyPartsTest) {
  // Token 1: Compound "一月", constraint: {"いち", "がつ"}, begin: 0, end: 3
  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("一月");
    t1->set_token_type(Token::COMPOUND);
    t1->add_pron_parts()->set_pron("いち");
    t1->add_pron_parts()->set_pron("がつ");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 3));

  SentencePathConstraint constraint(sentence, spans);

  // Path: 一月 (いちがつ) -- 1 subnode matches two parts
  MockNode n1{0, 3, {MockSubNode{"いちがつ"}}};
  std::vector<const MockNode*> path{&n1};
  EXPECT_TRUE(MatchesPathConstraint(absl::MakeConstSpan(path), constraint));
}

TEST(PathConstraintTest, SpecificSilNotMatchedAsAnySilTest) {
  // Tests trailing swallowable silence subnodes outside the token span.
  // A trailing generic silence subnode ("sil") at the end of the sentence is
  // swallowable per PathConstraintIsSpecialNode. However, a trailing specific
  // silence subnode ("sil-m") is NOT swallowable (IsConstraintSpecialPart is
  // false).
  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("東野宮");
    t1->set_token_type(Token::COMPOUND);
    t1->add_pron_parts()->set_pron("ひがしののみや");
    t1->add_pron_parts()->set_pron("sil");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 5));

  SentencePathConstraint constraint(sentence, spans);

  // A trailing any-sil subnode ("sil") should be swallowed and match.
  MockNode n1{0, 5, {MockSubNode{"ひがしののみや"}}};
  MockNode n_anysil{5, 5, {MockSubNode{"sil"}}};
  std::vector<const MockNode*> path_anysil{&n1, &n_anysil};
  EXPECT_TRUE(
      MatchesPathConstraint(absl::MakeConstSpan(path_anysil), constraint));

  // A trailing specific-sil subnode ("sil-m") should NOT be swallowed since
  // IsAnySilPrefix("sil-m") is false.
  MockNode n_specific_sil{5, 5, {MockSubNode{"sil-m"}}};
  std::vector<const MockNode*> path_specific_sil{&n1, &n_specific_sil};
  EXPECT_FALSE(MatchesPathConstraint(absl::MakeConstSpan(path_specific_sil),
                                     constraint));
}

TEST(PathConstraintTest, AnySilMatchesSpecificSilConstraintTest) {
  // A generic "sil" constraint part matches any silence subnode in the lattice
  // (including specific silences like "sil-m") as long as the silence subnode
  // is within the token span.
  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("東野宮");
    t1->set_token_type(Token::COMPOUND);
    t1->add_pron_parts()->set_pron("ひがしののみや");
    t1->add_pron_parts()->set_pron("sil");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 6));

  SentencePathConstraint constraint(sentence, spans);

  MockNode n1{0, 5, {MockSubNode{"ひがしののみや"}}};
  MockNode n_specific_sil{5, 6, {MockSubNode{"sil-m"}}};
  std::vector<const MockNode*> path{&n1, &n_specific_sil};
  EXPECT_TRUE(MatchesPathConstraint(absl::MakeConstSpan(path), constraint));
}

TEST(PathConstraintTest, ConsecutiveSilencesConstraintTest) {
  // A generic "sil" constraint part matches 0 or more consecutive silence
  // subnodes in the lattice (e.g. when a COMPOUND token spans multiple
  // punctuation marks like "、?").
  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("、?");
    t1->set_token_type(Token::COMPOUND);
    t1->add_pron_parts()->set_pron("sil");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 4));

  SentencePathConstraint constraint(sentence, spans);

  MockNode n1{0, 3, {MockSubNode{"sil-m"}}};
  MockNode n2{3, 4, {MockSubNode{"sil-s"}}};
  std::vector<const MockNode*> path{&n1, &n2};
  EXPECT_TRUE(MatchesPathConstraint(absl::MakeConstSpan(path), constraint));
}

TEST(PathConstraintTest, SpecificSilConstraintPartTest) {
  // A constraint part "sil-m" (specific silence, NOT IsAnySilPrefix) is not
  // special per IsConstraintSpecialPart, so it is included in constraint_pron
  // and matched via the non-wildcard fast path (FuzzyPronEq), consistent with
  // how PathConstraintIsSpecialNode treats "sil-m" subnodes as non-special.
  //
  // The "sil-m" subnode must be within the token span so that it is collected
  // into token_nodes and its pron is included in path_token_pron.
  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("東野宮");
    t1->set_token_type(Token::COMPOUND);
    t1->add_pron_parts()->set_pron("ひがしののみや");
    t1->add_pron_parts()->set_pron("sil-m");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 6));

  SentencePathConstraint constraint(sentence, spans);
  // constraint_pron = "ひがしののみやsil-m" (sil-m is NOT
  // IsConstraintSpecialPart)

  // Path: pron node [0,5) + sil-m node [5,6). Both within span [0,6).
  // path_token_pron = "ひがしののみやsil-m" → matches constraint_pron exactly.
  MockNode n1{0, 5, {MockSubNode{"ひがしののみや"}}};
  MockNode n_specific_sil{5, 6, {MockSubNode{"sil-m"}}};
  std::vector<const MockNode*> path_specific_sil{&n1, &n_specific_sil};
  EXPECT_TRUE(MatchesPathConstraint(absl::MakeConstSpan(path_specific_sil),
                                    constraint));

  // If the path has a generic "sil" instead of "sil-m", the path_token_pron
  // is "ひがしののみやsil" (sil is IsAnySilPrefix → IsConstraintSpecialPart,
  // so it's skipped), giving "ひがしののみや" ≠ constraint_pron → no match.
  MockNode n_anysil{5, 6, {MockSubNode{"sil"}}};
  std::vector<const MockNode*> path_anysil{&n1, &n_anysil};
  EXPECT_FALSE(
      MatchesPathConstraint(absl::MakeConstSpan(path_anysil), constraint));
}

TEST(PathConstraintTest, EmptyPronSubnodeTest) {
  // A constraint part "∅" should match a subnode with pron == "∅"
  // (kEmptyPron), not a subnode with an empty string pron.
  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("東野宮");
    t1->set_token_type(Token::COMPOUND);
    t1->add_pron_parts()->set_pron("ひがしののみや");
    t1->add_pron_parts()->set_pron("∅");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 5));

  SentencePathConstraint constraint(sentence, spans);

  // A trailing ∅ subnode should match the ∅ constraint part.
  MockNode n1{0, 5, {MockSubNode{"ひがしののみや"}}};
  MockNode n_empty{5, 5, {MockSubNode{"∅"}}};
  std::vector<const MockNode*> path_with_empty{&n1, &n_empty};
  EXPECT_TRUE(
      MatchesPathConstraint(absl::MakeConstSpan(path_with_empty), constraint));

  // A subnode with a literal empty string pron should NOT match "∅".
  MockNode n_empty_str{5, 5, {MockSubNode{""}}};
  std::vector<const MockNode*> path_with_empty_str{&n1, &n_empty_str};
  EXPECT_FALSE(MatchesPathConstraint(absl::MakeConstSpan(path_with_empty_str),
                                     constraint));
}

TEST(PathConstraintTest, EmptyPronFastPathTest) {
  // Explains why has_wildcard is NOT needed for "∅".
  // When a token contains "∅" but no wildcards or generic silences, it takes
  // the fast path (FuzzyPronEq). Because IsConstraintSpecialPart("∅") is true,
  // "∅" is excluded from constraint_pron and from path_token_pron, making
  // matching perfectly robust whether the lattice contains explicit "∅"
  // subnodes or not.
  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("東野宮");
    t1->set_token_type(Token::COMPOUND);
    t1->add_pron_parts()->set_pron("ひがし");
    t1->add_pron_parts()->set_pron("∅");
    t1->add_pron_parts()->set_pron("ののみや");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 5));

  SentencePathConstraint constraint(sentence, spans);
  // constraint_pron = "ひがしののみや" (has_wildcard = false)

  MockNode n1{0, 2, {MockSubNode{"ひがし"}}};
  MockNode n2{2, 5, {MockSubNode{"ののみや"}}};
  MockNode n_empty{2, 2, {MockSubNode{"∅"}}};

  // Case A: Path without explicit "∅" subnode. path_token_pron =
  // "ひがしののみや".
  std::vector<const MockNode*> path_no_empty{&n1, &n2};
  EXPECT_TRUE(
      MatchesPathConstraint(absl::MakeConstSpan(path_no_empty), constraint));

  // Case B: Path with explicit "∅" subnode. path_token_pron = "ひがしののみや".
  std::vector<const MockNode*> path_with_empty{&n1, &n_empty, &n2};
  EXPECT_TRUE(
      MatchesPathConstraint(absl::MakeConstSpan(path_with_empty), constraint));
}

TEST(PathConstraintTest, EmptyPronConstraintPartTest) {
  // Tests the kEmptyPron branch in MatchPathConstraint (wildcard path).
  // A "∅" constraint part matches either:
  //   (a) 0 subnodes (zero-subnode skip), or
  //   (b) exactly 1 subnode whose pron is kEmptyPron.
  // It does NOT consume a subnode with a regular pron.
  //
  // Use a wildcard token (has_wildcard=true) to exercise MatchPathConstraint.
  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("東野宮");
    t1->set_token_type(Token::COMPOUND);
    t1->add_pron_parts()->set_pron("ひがし");
    t1->add_pron_parts()->set_pron("∅");
    t1->add_pron_parts()->set_pron("*");  // wildcard forces MatchPathConstraint
    t1->add_pron_parts()->set_pron("みや");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 5));

  SentencePathConstraint constraint(sentence, spans);

  MockNode n_higashi{0, 2, {MockSubNode{"ひがし"}}};
  MockNode n_no{2, 3, {MockSubNode{"の"}}};
  MockNode n_miya{3, 5, {MockSubNode{"みや"}}};
  MockNode n_empty_sub{2, 2, {MockSubNode{"∅"}}};

  // (a) Zero-subnode skip: "∅" part skipped with no empty subnode between
  // ひがし and の … みや. The "*" wildcards over の.
  std::vector<const MockNode*> path_skip{&n_higashi, &n_no, &n_miya};
  EXPECT_TRUE(
      MatchesPathConstraint(absl::MakeConstSpan(path_skip), constraint));

  // (b) Explicit ∅ subnode consumed: "∅" part matches the ∅ subnode.
  // The "*" wildcard then matches の before みや.
  std::vector<const MockNode*> path_explicit{&n_higashi, &n_empty_sub, &n_no,
                                             &n_miya};
  EXPECT_TRUE(
      MatchesPathConstraint(absl::MakeConstSpan(path_explicit), constraint));

  // "∅" does NOT consume a regular pron subnode (の): the part after "∅"
  // is "*" which must still match at least 1 subnode, but here the only
  // available subnode after consuming ひがし is みや alone, leaving the "*"
  // unable to match both の and みや as two separate required parts.
  //
  // Specifically: {ひがし, みや} has no subnode for the "*" to consume before
  // みや matches the last part, so this must fail.
  MockNode n_nomiya{2, 5, {MockSubNode{"のみや"}}};
  std::vector<const MockNode*> path_no_wildcard_match{&n_higashi, &n_nomiya};
  EXPECT_FALSE(MatchesPathConstraint(
      absl::MakeConstSpan(path_no_wildcard_match), constraint));
}

TEST(PathConstraintTest, MultipleEmptyPronConstraintPartsTest) {
  // Multiple consecutive "∅" parts are each individually skipped (0 subnodes),
  // collectively matching 0 or more kEmptyPron subnodes.
  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("AB");
    t1->set_token_type(Token::COMPOUND);
    t1->add_pron_parts()->set_pron("*");  // wildcard forces MatchPathConstraint
    t1->add_pron_parts()->set_pron("∅");
    t1->add_pron_parts()->set_pron("∅");
    t1->add_pron_parts()->set_pron("みや");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 2));

  SentencePathConstraint constraint(sentence, spans);

  MockNode n_no{0, 1, {MockSubNode{"の"}}};
  MockNode n_miya{1, 2, {MockSubNode{"みや"}}};
  MockNode n_empty1{1, 1, {MockSubNode{"∅"}}};
  MockNode n_empty2{1, 1, {MockSubNode{"∅"}}};

  // Both "∅" parts skipped (zero-subnode), "*" matches の, then みや matches.
  std::vector<const MockNode*> path_both_skip{&n_no, &n_miya};
  EXPECT_TRUE(
      MatchesPathConstraint(absl::MakeConstSpan(path_both_skip), constraint));

  // One "∅" part consumes an explicit ∅ subnode, the other is skipped.
  std::vector<const MockNode*> path_one_empty{&n_no, &n_empty1, &n_miya};
  EXPECT_TRUE(
      MatchesPathConstraint(absl::MakeConstSpan(path_one_empty), constraint));

  // Both "∅" parts each consume an explicit ∅ subnode.
  std::vector<const MockNode*> path_two_empty{&n_no, &n_empty1, &n_empty2,
                                              &n_miya};
  EXPECT_TRUE(
      MatchesPathConstraint(absl::MakeConstSpan(path_two_empty), constraint));
}

TEST(DecodeWithPathConstraintSearchTest, UnsatisfiableWithManyPathsIsEmpty) {
  // Nodes of length 1 and 2 at every position split the token in
  // exponentially many ways, and every split is only rejected once the search
  // reaches the token's left edge.
  constexpr int kTextLength = 60;
  std::string text;
  for (int i = 0; i < kTextLength; ++i) text += "あ";
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText(text));
  for (int i = 0; i < kTextLength; ++i) {
    lattice.Insert(i, i + 1)->set_pron("あ");
    if (i + 2 <= kTextLength) lattice.Insert(i, i + 2)->set_pron("ああ");
  }

  AnnotatedSentence sentence;
  auto* token = sentence.add_tokens();
  token->set_surface(text);
  token->add_pron_parts()->set_pron("い");
  const std::vector<Span> spans = {Span::Build(0, 0, kTextLength)};
  lattice.set_sentence_path_constraint(SentencePathConstraint(sentence, spans));

  EXPECT_THAT(DecodeWithPathConstraintSearch(
                  lattice, [](const JapaneseNodeMecari&,
                              const JapaneseNodeMecari&) { return 0.0f; }),
              IsEmpty());
}

TEST(DecodeWithPathConstraintSearchTest,
     LongLiteralRunMatchesWithoutExplosion) {
  constexpr int kDashCount = 80;
  const std::string text(kDashCount, '-');
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText(text));
  for (int i = 0; i < kDashCount; ++i) {
    lattice.Insert(i, i + 1)->set_pron("*");
    if (i + 2 <= kDashCount) lattice.Insert(i, i + 2)->set_pron("*");
    if (i + 3 <= kDashCount) lattice.Insert(i, i + 3)->set_pron("*");
  }

  AnnotatedSentence sentence;
  auto* token = sentence.add_tokens();
  token->set_surface(text);
  token->set_token_type(Token::LITERAL);
  token->add_pron_parts()->set_pron("*");
  const std::vector<Span> spans = {Span::Build(0, 0, kDashCount)};
  lattice.set_sentence_path_constraint(SentencePathConstraint(sentence, spans));

  auto path = DecodeWithPathConstraintSearch(
      lattice, [](const JapaneseNodeMecari&, const JapaneseNodeMecari&) {
        return 0.0f;
      });
  EXPECT_FALSE(path.empty());
}

TEST(DecodeWithPathConstraintSearchTest,
     CompoundTokenDoesNotPruneValidPronunciationViaIntermediateDeduplication) {
  const std::string text = "ABC";
  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(lattice.SetText(text));

  auto* node_a = lattice.Insert(0, 1);
  node_a->set_pron("あ");
  node_a->score = 1.0f;

  auto* node_b = lattice.Insert(1, 2);
  node_b->set_pron("い");
  node_b->score = 1.0f;

  auto* node_c_good = lattice.Insert(2, 3);
  node_c_good->set_pron("う");
  node_c_good->score = 5.0f;

  auto* node_c_bad = lattice.Insert(2, 3);
  node_c_bad->set_pron("え");
  node_c_bad->score = 10.0f;

  AnnotatedSentence sentence;
  auto* token = sentence.add_tokens();
  token->set_surface(text);
  token->set_token_type(Token::COMPOUND);
  token->add_pron_parts()->set_pron("あいう");
  const std::vector<Span> spans = {Span::Build(0, 0, 3)};
  lattice.set_sentence_path_constraint(SentencePathConstraint(sentence, spans));

  auto path = DecodeWithPathConstraintSearch(
      lattice, [](const JapaneseNodeMecari& lnode, const JapaneseNodeMecari&) {
        return lnode.score;
      });
  EXPECT_THAT(path, ::testing::ElementsAre(node_a, node_b, node_c_good));
}

}  // namespace
}  // namespace mecari
