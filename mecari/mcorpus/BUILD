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
    name = "cst",
    hdrs = ["cst.h"],
)

cc_library(
    name = "cst_parse",
    srcs = ["cst_parse.cc"],
    hdrs = ["cst_parse.h"],
    deps = [
        ":cst",
        ":defs",
        "@abseil-cpp//absl/base:core_headers",
        "@abseil-cpp//absl/log",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
        "@subako_nlp//subako_nlp/unicode:utf8_decode",
    ],
)

cc_test(
    name = "cst_parse_test",
    srcs = ["cst_parse_test.cc"],
    deps = [
        ":cst",
        ":cst_parse",
        "//mecari/testing:mecari_test_main",
    ],
)

cc_library(
    name = "cst_print",
    srcs = ["cst_print.cc"],
    hdrs = ["cst_print.h"],
    deps = [
        ":cst",
        ":defs",
        "@abseil-cpp//absl/strings",
    ],
)

cc_test(
    name = "cst_print_test",
    srcs = ["cst_print_test.cc"],
    deps = [
        ":cst",
        ":cst_print",
        "//mecari/testing:mecari_test_main",
    ],
)

cc_library(
    name = "defs",
    hdrs = ["defs.h"],
)
