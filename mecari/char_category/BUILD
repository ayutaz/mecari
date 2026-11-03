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
    name = "char_category_enum",
    hdrs = ["char_category_enum.h"],
)

cc_library(
    name = "char_category_internal",
    srcs = ["char_category_internal.cc"],
    hdrs = ["char_category_internal.h"],
    deps = [
        ":char_category_enum",
        "@icu//icu4c/source/common:platform",
    ],
)

genrule(
    name = "char_category_bmp_table_gen",
    outs = ["char_category_bmp_table.cc"],
    cmd = "$(execpath //mecari/char_category/tools:make_char_category_table) > $@",
    tools = ["//mecari/char_category/tools:make_char_category_table"],
)

cc_library(
    name = "char_category",
    srcs = [":char_category_bmp_table_gen"],
    hdrs = [
        "char_category.h",
        "char_category_bmp_table.h",
    ],
    deps = [
        ":char_category_enum",
        ":char_category_internal",
        "@abseil-cpp//absl/base:core_headers",
    ],
)

cc_test(
    name = "char_category_test",
    srcs = ["char_category_test.cc"],
    deps = [
        ":char_category",
        ":char_category_enum",
        "//mecari/testing:mecari_test_main",
    ],
)

cc_library(
    name = "japanese_char_categories",
    srcs = ["japanese_char_categories.cc"],
    hdrs = ["japanese_char_categories.h"],
    deps = [
        ":char_category",
        ":char_category_enum",
        "//mecari:text",
        "@abseil-cpp//absl/strings",
    ],
)

cc_test(
    name = "japanese_char_categories_test",
    srcs = ["japanese_char_categories_test.cc"],
    deps = [
        ":char_category",
        ":char_category_enum",
        ":japanese_char_categories",
        "//mecari:text",
        "//mecari/testing:mecari_test_main",
    ],
)
