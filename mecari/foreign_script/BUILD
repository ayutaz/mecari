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
    name = "romaji_to_hiragana_pron",
    srcs = ["romaji_to_hiragana_pron.cc"],
    hdrs = ["romaji_to_hiragana_pron.h"],
    deps = [
        "@abseil-cpp//absl/base:core_headers",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/strings",
    ],
)

cc_test(
    name = "romaji_to_hiragana_pron_test",
    srcs = ["romaji_to_hiragana_pron_test.cc"],
    deps = [
        ":romaji_to_hiragana_pron",
        "//mecari/testing:mecari_test_main",
    ],
)

cc_library(
    name = "japanese_transliterator",
    srcs = ["japanese_transliterator.cc"],
    hdrs = ["japanese_transliterator.h"],
    deps = [
        ":icu_transliterator_to_latin",
        ":romaji_to_hiragana_pron",
        "//mecari:analyzer_diagnostics",
        "//mecari:japanese_util",
        "//mecari/foreign_script/foreign_to_kana",
        "//mecari/foreign_script/foreign_to_kana:foreign_to_kana_model_data_cc_fbs_lite",
        "//mecari/foreign_script/foreign_to_kana/vocabulary:g2p_vocabulary",
        "@abseil-cpp//absl/base:core_headers",
        "@abseil-cpp//absl/memory",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
    ],
)

cc_test(
    name = "japanese_transliterator_test",
    srcs = ["japanese_transliterator_test.cc"],
    deps = [
        ":japanese_transliterator",
        "//mecari:analyzer_diagnostics",
        "//mecari:base_japanese_lattice",
        "//mecari:base_japanese_node",
        "//mecari/testing:mecari_test_main",
        "@abseil-cpp//absl/log:check",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings:string_view",
    ],
)

cc_library(
    name = "icu_transliterator_to_latin",
    srcs = ["icu_transliterator_to_latin.cc"],
    hdrs = ["icu_transliterator_to_latin.h"],
    deps = [
        "@abseil-cpp//absl/memory",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
        "@icu//icu4c/source/i18n:collation",  # buildcleaner: keep
    ],
)

cc_test(
    name = "icu_transliterator_to_latin_test",
    srcs = ["icu_transliterator_to_latin_test.cc"],
    deps = [
        ":icu_transliterator_to_latin",
        "//mecari/testing:mecari_test_main",
        "@abseil-cpp//absl/log:check",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
    ],
)
