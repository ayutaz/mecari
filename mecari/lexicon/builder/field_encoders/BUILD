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

package(
    default_applicable_licenses = ["//mecari:license"],
    default_visibility = ["//visibility:public"],
)

cc_library(
    name = "japanese_mecab_context_info_encoder",
    hdrs = ["japanese_mecab_context_info_encoder.h"],
    deps = [
        "//mecari/mecab_mozc:mecab_context_info",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_macros",
        "@subako_nlp//subako_nlp/hamlex/builder/encoders:varint32_encoder",
    ],
)
