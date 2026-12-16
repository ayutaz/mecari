// Copyright 2026 Google LLC.
// Modified 2026 by The Mecari Keihan fork contributors.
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

#ifndef MECARI_BASE_JAPANESE_NODE_H_
#define MECARI_BASE_JAPANESE_NODE_H_

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <optional>
#include <ostream>
#include <string>

#include "absl/base/optimization.h"
#include "absl/container/inlined_vector.h"
#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/numeric/bits.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "absl/strings/strip.h"
#include "absl/types/span.h"
#include "mecari/keihan_lexical_accent.h"
#include "mecari/lexicon/japanese_dictionary_tag.h"
#include "mecari/pitch_accent/japanese_accent_label.h"
#include "mecari/semiotic/japanese_semiotic_type.h"
#include "mecari/special_prons.h"
#include "subako_nlp/text_lattice/text_lattice_node.h"

namespace mecari {

// An ordered list of lexical accent types ≤ 31.
class LexicalAccentTypes {
  using MaskT = uint32_t;

 public:
  static constexpr MaskT kMaxValue = sizeof(MaskT) * 8 - 1;

  class Iterator {
   public:
    using iterator_category = std::forward_iterator_tag;
    using value_type = uint8_t;
    using pointer = void;
    using reference = value_type&;
    using difference_type = int;

    Iterator() : mask_(0) {}
    explicit Iterator(MaskT mask) : mask_(mask) {}

    value_type operator*() const { return absl::countr_zero(mask_); }

    Iterator& operator++() {
      DCHECK_NE(mask_, 0);
      mask_ &= mask_ - 1;
      return *this;
    }

    Iterator operator++(int) {
      Iterator result = *this;
      ++(*this);
      return result;
    }

    bool operator==(const Iterator& other) const {
      return mask_ == other.mask_;
    }
    bool operator!=(const Iterator& other) const { return !(*this == other); }

   private:
    MaskT mask_;
  };
  using value_type = Iterator::value_type;

  LexicalAccentTypes() = default;
  explicit LexicalAccentTypes(MaskT mask) : mask_(mask) {}
  template <typename UInt>
  explicit LexicalAccentTypes(absl::Span<const UInt> mask)
      : mask_(MakeMask(mask)) {}

  Iterator begin() const { return Iterator(mask_); }
  Iterator end() const { return Iterator(0); }
  size_t size() const { return absl::popcount(mask_); }
  bool empty() const { return mask_ == 0; }

 private:
  template <typename UInt>
  static MaskT MakeMask(absl::Span<const UInt> values) {
    MaskT result = 0;
    for (const uint8_t lex_accent : values) {
      if (ABSL_PREDICT_FALSE(lex_accent > kMaxValue)) {
        LOG(WARNING) << "Lexical accent out of range: "
                     << static_cast<int>(lex_accent);
        continue;
      }
      result |= 1u << lex_accent;
    }
    return result;
  }

  MaskT mask_ = 0;
};

static_assert(std::forward_iterator<LexicalAccentTypes::Iterator>);

// A basic Japanese node stores a pron and lexical accent types.
class BaseJapaneseSubNode {
 public:
  BaseJapaneseSubNode() = default;
  explicit BaseJapaneseSubNode(absl::string_view pron) { set_pron(pron); }
  BaseJapaneseSubNode(absl::string_view pron, absl::string_view spelling) {
    set_pron(pron);
    set_spelling(spelling);
  }
  BaseJapaneseSubNode(absl::string_view pron,
                      absl::Span<const uint8_t> lex_accents) {
    set_pron(pron);
    set_lex_accent_type(lex_accents);
  }
  BaseJapaneseSubNode(absl::string_view pron, absl::string_view spelling,
                      absl::Span<const uint8_t> lex_accents) {
    set_pron(pron);
    set_spelling(spelling);
    set_lex_accent_type(lex_accents);
  }

  absl::string_view pron() const {
    return absl::string_view(pron_ptr_, pron_len_);
  }
  void set_pron(absl::string_view pron) {
    DCHECK_LE(pron.size(), std::numeric_limits<uint16_t>::max());
    pron_ptr_ = pron.data();
    pron_len_ = pron.size();
  }

  absl::string_view spelling() const {
    return absl::string_view(spelling_ptr_, spelling_len_);
  }
  void set_spelling(absl::string_view spelling) {
    DCHECK_LE(spelling.size(), std::numeric_limits<uint16_t>::max());
    spelling_ptr_ = spelling.data();
    spelling_len_ = spelling.size();
  }

  // Default accent type (from the lexicon or verbalization output).
  LexicalAccentTypes lex_accent_type() const { return lex_accent_type_; }
  template <typename UInt>
  void set_lex_accent_type(absl::Span<const UInt> lex_accent_type) {
    lex_accent_type_ = LexicalAccentTypes{lex_accent_type};
  }
  void copy_lex_accent_type_from(const BaseJapaneseSubNode& other) {
    lex_accent_type_ = other.lex_accent_type_;
    keihan_lex_accents_ = other.keihan_lex_accents_;
  }

  // Keihan-type (京阪式) lexical accents (from a Keihan-type lexicon), kept
  // separately from the Tokyo-type `lex_accent_type()`. Empty for Tokyo-type
  // lexicons.
  const KeihanLexicalAccents& keihan_lex_accents() const {
    return keihan_lex_accents_;
  }
  void set_keihan_lex_accents(const KeihanLexicalAccents& accents) {
    keihan_lex_accents_ = accents;
  }

  // Sets the lexical accents of a compiled-lexicon pron part: values below
  // `kKeihanLexicalAccentLexiconOffset` are Tokyo-type accent types, the
  // others are Keihan-type accents.
  template <typename UInt>
  void set_lexicon_accents(absl::Span<const UInt> accents) {
    keihan_lex_accents_ = {};
    bool has_keihan = false;
    for (const UInt accent : accents) {
      has_keihan |= accent >= kKeihanLexicalAccentLexiconOffset;
    }
    if (ABSL_PREDICT_TRUE(!has_keihan)) {
      set_lex_accent_type(accents);
      return;
    }
    absl::InlinedVector<UInt, 4> tokyo, keihan_codes;
    for (const UInt accent : accents) {
      if (accent >= kKeihanLexicalAccentLexiconOffset) {
        keihan_codes.push_back(accent - kKeihanLexicalAccentLexiconOffset);
      } else {
        tokyo.push_back(accent);
      }
    }
    set_lex_accent_type(absl::MakeConstSpan(tokyo));
    keihan_lex_accents_ =
        KeihanLexicalAccents::FromCodes(absl::MakeConstSpan(keihan_codes));
  }

  // For compatibility with accent markup, the concrete class must implement:
  //
  //     // The oracle accent (usually set via markup)
  //     std::optional<Accent> oracle_accent();
  //     void set_oracle_accent(bool begin_group, std::uint8_t type,
  //                            bool low_onset = false);
  //
  //     // Predicted accent, if available.
  //     std::optional<Accent> predicted_accent()
  //
  //     // Model-predicted accent (incorporating valid oracle constraints), or
  //     // `oracle_accent()` if the model does not predict accents:
  //     std::optional<Accent> accent()
  //
  // Two implementations of these methods are available:
  //
  // 1.  `JapaneseSubNodeInlineOracleAccentData`.
  //     Stores only the oracle accent, inline.
  //
  // 2.  `JapaneseSubNodeAccentLabelData`.
  //     Stores oracle and predicted accent in a separate object.

 private:
  const char* pron_ptr_ = nullptr;
  const char* spelling_ptr_ = nullptr;
  KeihanLexicalAccents keihan_lex_accents_;
  LexicalAccentTypes lex_accent_type_;
  uint16_t pron_len_ = 0;
  uint16_t spelling_len_ = 0;
};

template <typename NodeT>
absl::string_view GetJapaneseSubNodeSpellingOrPron(
    const NodeT& node, const BaseJapaneseSubNode& subnode) {
  if (!subnode.spelling().empty()) return subnode.spelling();
  if (node.subnodes.size() == 1) return node.surface();
  if (!IsSpecialPron(subnode.pron())) return subnode.pron();
  return {};
}

inline void PrintPron(std::string* out, const BaseJapaneseSubNode& subnode) {
  absl::StrAppend(out, subnode.pron());
  if (!subnode.lex_accent_type().empty())
    absl::StrAppend(out, "_", absl::StrJoin(subnode.lex_accent_type(), ","));
}

inline std::ostream& operator<<(std::ostream& out,
                                const BaseJapaneseSubNode& subnode) {
  std::string out_str;
  PrintPron(&out_str, subnode);
  out << out_str;
  return out;
}

template <std::derived_from<BaseJapaneseSubNode> SubNodeT,
          typename Base = ::subako_nlp::TextLatticeNodeWithPrevConstraints<>>
struct BaseJapaneseNode : public Base {
  using Base::Base;
  using Base::begin;
  using Base::end;
  using Base::surface;
  using value_type = SubNodeT;

  // Currently, most nodes have exactly 1 subnode.
  // Only semiotic classes, such as numbers, have multiple subnodes.
  absl::InlinedVector<SubNodeT, 1> subnodes;

  std::uint16_t attribute = 0;
  JapaneseDictionaryTagMaskType tags_mask = 0;
  JapaneseSemioticType semiotic_type = JapaneseSemioticType::NONE;

  // Node attribute
  enum {
    // Node that does not come from the lexicon.
    UNK_NODE = 1,
    // Node which should be removed from the search graph.
    INVALID_NODE = 1 << 1,
    // Compound node which are not correctly handled by partial decoding.
    COMPOUND_NODE = 1 << 2,
    // Has a special bonus score in training.
    MARGIN_BONUS_NODE = 1 << 3,

    // Partially annotated node.
    //
    // When multiple oracle paths exist during training,
    // all nodes on this path are marked as PARTIAL_NODE.
    // LITERAL_NODEs are always also marked as PARTIAL_NODE.
    //
    // We do not populate gradient from such nodes during training.
    PARTIAL_NODE = 1 << 4,

    // Node that derived from a LITERAL token.
    //
    // These nodes are used in training and indicate unannotated input.
    // All LITERAL_NODEs are also marked as PARTIAL_NODE.
    // We do not populate gradient from such nodes during training.
    LITERAL_NODE = 1 << 5,

    // A node derived from a passthrough token.
    //
    // For a passthrough token, we insert a single passthrough node,
    // and remove all other nodes contained in this node's span
    //
    // All passthrough nodes are also marked as PARTIAL_NODE and LITERAL_NODE.
    // Passthrough nodes are never marked as ANNOTATION_INSERTED.
    //
    // We do not populate gradient from this node during training.
    PASSTHROUGH_NODE = 1 << 13,

    // Node derived from a "sil" token.
    ANY_SIL_NODE = 1 << 6,

    // Nodes that participate in counter suffix sandhi.
    // Only nodes that are inserted by sandhi have this attribute (or nodes that
    // match the would-be inserted nodes).
    COUNTER_SANDHI_NUM = 1 << 7,
    COUNTER_SANDHI_SUF = 1 << 8,

    // Generated prons
    ASWD = 1 << 10,  // Read as word (ASWD = as word)
    LSEQ = 1 << 11,  // Read letter-by-letter (LSEQ = letter sequence)

    // Node derived from an AnnotatedSentence token (as opposed to matched).
    // Note that LITERAL_NODEs do not have this attribute.
    ANNOTATION_INSERTED = 1 << 9,

    // Node that matched a non-* pron constraint or a semiotic type constraint.
    ANNOTATION_MATCH = 1 << 12,

    // Node that was partially aligned in `japanese_annotation_populator.
    // This is intended to ease debugging of alignment failures.
    PARTIALLY_ALIGNED_NODE = 1 << 14,
  };

  void set_pron(absl::string_view pron,
                std::initializer_list<std::uint8_t> lex_accent_type = {}) {
    subnodes.clear();
    auto& subnode = subnodes.emplace_back();
    subnode.set_pron(pron);
    subnode.set_lex_accent_type(absl::Span<const uint8_t>(lex_accent_type));
  }

  void set_prons(std::initializer_list<absl::string_view> prons) {
    subnodes.clear();
    subnodes.reserve(prons.size());
    for (const absl::string_view pron : prons)
      subnodes.push_back(SubNodeT(pron));
  }

  void add_pron(absl::string_view pron, absl::string_view spelling,
                std::initializer_list<std::uint8_t> lex_accent_type = {}) {
    auto& subnode = subnodes.emplace_back();
    subnode.set_pron(pron);
    subnode.set_spelling(spelling);
    subnode.set_lex_accent_type(absl::Span<const uint8_t>(lex_accent_type));
  }

  void add_pron(absl::string_view pron,
                std::initializer_list<std::uint8_t> lex_accent_type = {}) {
    add_pron(pron, {}, lex_accent_type);
  }

  std::string concat_pron() const {
    std::string result;
    for (const auto& n : subnodes) absl::StrAppend(&result, n.pron());
    return result;
  }

  // Byte size of the concated of all prons in the subnodes.
  std::size_t prons_size() const {
    std::size_t result = 0;
    for (const auto& n : subnodes) result += n.pron().size();
    return result;
  }

  // Whether the concatenation of all prons in the subnodes is equal to the
  // given pron.
  bool prons_eq(absl::string_view pron) const {
    for (const auto& n : subnodes) {
      if (!absl::ConsumePrefix(&pron, n.pron())) return false;
    }
    return pron.empty();
  }

  bool is_annotation_mismatch() const { return has_attribute(INVALID_NODE); }

  bool is_annotation_inserted() const {
    return has_attribute(ANNOTATION_INSERTED);
  }

  void Clear() {
    Base::Clear();
    subnodes.clear();
    subnodes.shrink_to_fit();
    attribute = 0;
    tags_mask = 0;
    semiotic_type = JapaneseSemioticType::NONE;
  }

  bool has_attribute(int attr) const { return attribute & attr; }
  void add_attribute(int attr) { attribute |= attr; }
  void remove_attribute(int attr) { attribute &= ~attr; }
  void clear_attribute() { attribute = 0; }

  bool has_tag(JapaneseDictionaryTag tag) const {
    return tags_mask & static_cast<JapaneseDictionaryTagMaskType>(tag);
  }
  bool has_any_tag(JapaneseDictionaryTagMaskType tag) const {
    return tags_mask & tag;
  }
  void add_tag(JapaneseDictionaryTag tag) {
    tags_mask |= static_cast<JapaneseDictionaryTagMaskType>(tag);
  }
  void set_tags(JapaneseDictionaryTagMaskType mask) { tags_mask = mask; }

  bool has_semiotic_type() const {
    return semiotic_type != JapaneseSemioticType::NONE;
  }

  absl::string_view semiotic_type_string() const {
    return JapaneseSemioticTypeString(semiotic_type);
  }

  void DebugAttributes(std::string* out) const {
    if (has_attribute(UNK_NODE)) out->append(" UNK");
    if (has_attribute(INVALID_NODE)) out->append(" INVALID");
    if (has_attribute(COMPOUND_NODE)) out->append(" COMPOUND");
    if (has_attribute(MARGIN_BONUS_NODE)) out->append(" MARGIN_BONUS");
    if (has_attribute(PASSTHROUGH_NODE)) out->append(" PASSTHROUGH");
    if (has_attribute(PARTIAL_NODE)) out->append(" PARTIAL");
    if (has_attribute(LITERAL_NODE)) out->append(" LITERAL");
    if (has_attribute(ANY_SIL_NODE)) out->append(" ANY_SIL");
    if (has_attribute(COUNTER_SANDHI_SUF)) out->append(" COUNTER_SANDHI_SUF");
    if (has_attribute(COUNTER_SANDHI_NUM)) out->append(" COUNTER_SANDHI_NUM");
    if (has_attribute(ASWD)) out->append(" ASWD");
    if (has_attribute(LSEQ)) out->append(" LSEQ");
    if (has_attribute(ANNOTATION_INSERTED)) out->append(" ANNOTATION_INSERTED");
    if (has_attribute(ANNOTATION_MATCH)) out->append(" ANNOTATION_MATCH");
    if (has_attribute(PARTIALLY_ALIGNED_NODE)) {
      out->append(" PARTIALLY_ALIGNED");
    }
    if (semiotic_type != JapaneseSemioticType::NONE)
      absl::StrAppend(out, " ", JapaneseSemioticTypeString(semiotic_type));
  }

  void DebugSurfaceAndPron(std::string* out) const {
    absl::StrAppend(out, surface(), " ",
                    absl::StrJoin(subnodes, " ", absl::StreamFormatter()));
  }

  std::string DebugString() const {
    std::string result;
    DebugSurfaceAndPron(&result);
    absl::StrAppend(&result, " ", begin(), " ", end());
    DebugAttributes(&result);
    return result;
  }
};

template <typename SubNodeT>
inline std::ostream& operator<<(std::ostream& out,
                                const BaseJapaneseNode<SubNodeT>& node) {
  return out << node.DebugString();
}

// Finds the concatenation of all node's prons in the given `haystack` string.
template <typename SubNodeT>
std::size_t FindProns(absl::string_view haystack,
                      const BaseJapaneseNode<SubNodeT>& needle_node,
                      std::size_t pos = 0) {
  const auto& subnodes = needle_node.subnodes;
  if (subnodes.empty() || haystack.empty()) return absl::string_view::npos;
  haystack.remove_prefix(pos);
  const std::size_t needle_len = needle_node.prons_size();
  while (true) {
    const std::size_t begin = haystack.find(subnodes[0].pron());
    if (begin == absl::string_view::npos ||
        haystack.size() - begin < needle_len) {
      return absl::string_view::npos;
    }
    std::size_t consumed = begin + subnodes[0].pron().size();
    haystack.remove_prefix(consumed);
    bool rest_matched = true;
    for (int i = 1; i < subnodes.size(); ++i) {
      consumed += subnodes[i].pron().size();
      if (!absl::ConsumePrefix(&haystack, subnodes[i].pron())) {
        haystack.remove_prefix(subnodes[i].pron().size());
        rest_matched = false;
        break;
      }
    }
    if (rest_matched) {
      return pos + begin;
    }
    pos += consumed;
  }
}

// Oracle accent stored inline.
struct JapaneseSubNodeInlineOracleAccentData {
  std::uint8_t encoded_oracle_accent = 0;

  std::optional<JapaneseAccentLabel> oracle_accent() const {
    return DecodeOptionalAccentLabel(encoded_oracle_accent);
  }

  std::optional<JapaneseAccentLabel> predicted_accent() const {
    return std::nullopt;
  }

  std::optional<JapaneseAccentLabel> accent() const { return oracle_accent(); }

  void set_oracle_accent(bool begin_group, std::uint8_t type,
                         bool low_onset = false) {
    encoded_oracle_accent = 1 + EncodeAccentLabel(begin_group, type, low_onset);
  }
};

}  // namespace mecari

#endif  // MECARI_BASE_JAPANESE_NODE_H_
