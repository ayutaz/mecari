# Copyright 2026 Google LLC.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

load("@rules_cc//cc:cc_library.bzl", "cc_library")
load("@rules_cc//cc:cc_test.bzl", "cc_test")

package(
    default_applicable_licenses = ["//mecari:license"],
    default_visibility = ["//visibility:public"],
)

cc_library(
    name = "fuzzy_token_to_node_aligner",
    srcs = ["fuzzy_token_to_node_aligner.cc"],
    hdrs = ["fuzzy_token_to_node_aligner.h"],
    deps = [
        "//mecari:corpus_cc_proto",
        "//mecari:japanese_moras",
        "//mecari/pitch_accent:accent_label",
        "//mecari/pitch_accent:japanese_accent_label",
        "@abseil-cpp//absl/log:check",
        "@abseil-cpp//absl/strings:string_view",
        "@abseil-cpp//absl/types:span",
        "@subako_nlp//subako_nlp/mallocator",
    ],
)

cc_test(
    name = "fuzzy_token_to_node_aligner_test",
    srcs = ["fuzzy_token_to_node_aligner_test.cc"],
    deps = [
        ":fuzzy_token_to_node_aligner",
        "//mecari:corpus_cc_proto",
        "//mecari:japanese_node_debug",
        "//mecari:japanese_node_mecari",
        "//mecari:japanese_node_mecari_pron_only",
        "//mecari/mecab_mozc:japanese_node_mecab",
        "//mecari/pitch_accent:accent_label",
        "//mecari/testing:mecari_test_main",
        "//mecari/testing:parse_text_proto",
        "@subako_nlp//subako_nlp/mallocator",
    ],
)

cc_library(
    name = "japanese_fuzzy_pron_match",
    srcs = ["japanese_fuzzy_pron_match.cc"],
    hdrs = ["japanese_fuzzy_pron_match.h"],
    deps = [
        "@abseil-cpp//absl/algorithm:container",
        "@abseil-cpp//absl/container:btree",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/strings",
        "@marisa-trie//:marisa-trie",
        "@subako_nlp//subako_nlp/unicode:utf8_decode",
    ],
)

cc_test(
    name = "japanese_fuzzy_pron_match_test",
    srcs = ["japanese_fuzzy_pron_match_test.cc"],
    deps = [
        ":japanese_fuzzy_pron_match",
        "//mecari/testing:mecari_test_main",
    ],
)
