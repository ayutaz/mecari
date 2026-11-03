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

// Concrete syntax tree.
#ifndef MECARI_MCORPUS_CST_H_
#define MECARI_MCORPUS_CST_H_

#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace mcorpus {

/**
 * Concrete syntax tree.
 *
 * The string data throughout the CST is owned by the structs themselves.
 *
 * This is because this format is intended for human annotation,
 * so the dataset sizes are small enough that we do not have to worry about
 * allocation efficiency.
 */
struct Cst {
  struct TokenUnannotated {
    std::string text;

    bool operator==(const TokenUnannotated& b) const { return text == b.text; }
    bool operator!=(const TokenUnannotated& b) const { return !(*this == b); }
  };

  struct TokenWithPron {
    std::string text;
    std::string pron;
    bool explicit_span;

    bool operator==(const TokenWithPron& b) const {
      return text == b.text && pron == b.pron &&
             explicit_span == b.explicit_span;
    }
    bool operator!=(const TokenWithPron& b) const { return !(*this == b); }
  };

  struct TokenWithPronAndAccent {
    std::string text;
    std::string pron;
    bool explicit_span;

    bool operator==(const TokenWithPronAndAccent& b) const {
      return text == b.text && pron == b.pron &&
             explicit_span == b.explicit_span;
    }
    bool operator!=(const TokenWithPronAndAccent& b) const {
      return !(*this == b);
    }
  };

  using Token =
      std::variant<TokenUnannotated, TokenWithPron, TokenWithPronAndAccent>;

  struct Comment {
    std::string preceding_whitespace;
    std::string comment;

    bool operator==(const Comment& b) const {
      return preceding_whitespace == b.preceding_whitespace &&
             comment == b.comment;
    }
    bool operator!=(const Comment& b) const { return !(*this == b); }
  };

  struct Line {
    std::vector<Token> tokens;
    std::optional<Comment> comment;

    bool operator==(const Line& b) const {
      return tokens == b.tokens && comment == b.comment;
    }
    bool operator!=(const Line& b) const { return !(*this == b); }

    void Clear() {
      tokens.clear();
      comment.reset();
    }
  };

  std::vector<Line> lines;

  bool operator==(const Cst& b) const { return lines == b.lines; }
  bool operator!=(const Cst& b) const { return !(*this == b); }

  void Clear() { lines.clear(); }
};

}  // namespace mcorpus

#endif  // MECARI_MCORPUS_CST_H_
