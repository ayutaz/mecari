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

#ifndef MECARI_JAPANESE_NODE_DEBUG_H_
#define MECARI_JAPANESE_NODE_DEBUG_H_

#include <optional>
#include <string>

#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "mecari/base_japanese_node.h"
#include "mecari/pitch_accent/japanese_accent_label.h"

namespace mecari {

namespace node_debug_internal {

void AppendSubNode(std::string* out, absl::string_view subnode_pron,
                   std::optional<JapaneseAccentLabel> accent);

}  // namespace node_debug_internal

template <typename SubNodeT>
void AppendSubNodeAccentDebugString(const SubNodeT& subnode,
                                    std::optional<JapaneseAccentLabel> accent,
                                    std::string* out) {
  node_debug_internal::AppendSubNode(out, subnode.pron(), accent);
}

template <typename SubNodeT>
std::string SubNodeAccentDebugString(
    const SubNodeT& subnode, std::optional<JapaneseAccentLabel> accent) {
  std::string result;
  AppendSubNodeAccentDebugString(subnode, accent, &result);
  return result;
}

template <typename NodeT>
std::string NodeOracleAccentsDebugString(const NodeT& node) {
  return absl::StrJoin(
      node.subnodes, " ",
      [](std::string* out, const typename NodeT::value_type& subnode) {
        node_debug_internal::AppendSubNode(out, subnode.pron(),
                                           subnode.oracle_accent());
      });
}

template <typename NodeT>
std::string NodeAccentsDebugString(const NodeT& node) {
  return absl::StrJoin(
      node.subnodes, " ",
      [](std::string* out, const typename NodeT::value_type& subnode) {
        node_debug_internal::AppendSubNode(out, subnode.pron(),
                                           subnode.accent());
      });
}

}  // namespace mecari

#endif  // MECARI_JAPANESE_NODE_DEBUG_H_
