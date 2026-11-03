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

#include <string>
#include <vector>

#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "benchmark/benchmark.h"
#include "mecari/corpus.pb.h"
#include "mecari/path_constraint.h"
#include "mecari/span.h"
#include "mecari/testing/path_constraint_testing.h"

namespace mecari {
namespace {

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

// Fast Path Benchmark (No Wildcards)
void BM_FastPathMatch(benchmark::State& state) {
  AnnotatedSentence sentence;
  {
    auto* t1 = sentence.add_tokens();
    t1->set_surface("東");
    t1->add_pron_parts()->set_pron("ひがし");

    auto* t2 = sentence.add_tokens();
    t2->set_surface("野宮");
    t2->add_pron_parts()->set_pron("ののみや");
  }

  std::vector<Span> spans;
  spans.push_back(Span::Build(0, 0, 2));
  spans.push_back(Span::Build(2, 2, 5));

  SentencePathConstraint constraint(sentence, spans);

  MockNode n1{0, 2, {MockSubNode{"ひがし"}}};
  MockNode n2{2, 5, {MockSubNode{"ののみや"}}};
  std::vector<const MockNode*> path{&n1, &n2};

  for (auto _ : state) {
    bool result = MatchesPathConstraint(absl::MakeConstSpan(path), constraint);
    benchmark::DoNotOptimize(result);
  }
}
BENCHMARK(BM_FastPathMatch);

// Wildcard DP Recursion Benchmark
void BM_WildcardMatch(benchmark::State& state) {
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

  MockNode n1{0, 2, {MockSubNode{"ひがし"}}};
  MockNode n2{2, 3, {MockSubNode{"の"}}};
  MockNode n3{3, 4, {MockSubNode{"の"}}};
  MockNode n4{4, 5, {MockSubNode{"みや"}}};
  std::vector<const MockNode*> path{&n1, &n2, &n3, &n4};

  for (auto _ : state) {
    bool result = MatchesPathConstraint(absl::MakeConstSpan(path), constraint);
    benchmark::DoNotOptimize(result);
  }
}
BENCHMARK(BM_WildcardMatch);

}  // namespace
}  // namespace mecari
