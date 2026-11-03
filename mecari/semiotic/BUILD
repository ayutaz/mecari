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

load("@gloop//gloop/tools/build_defs/cc:cc_embed_data.bzl", "cc_embed_data")
load("@rules_cc//cc:cc_library.bzl", "cc_library")
load("@rules_cc//cc:cc_test.bzl", "cc_test")
load("//mecari/bazel:marisa.bzl", "build_marisa_dictionary")

package(
    default_applicable_licenses = ["//mecari:license"],
    default_visibility = ["//visibility:public"],
)

cc_library(
    name = "japanese_semiotic_type",
    hdrs = ["japanese_semiotic_type.h"],
    deps = [
        "//mecari:corpus_cc_proto",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
    ],
)

cc_library(
    name = "japanese_ascii_verbalization",
    srcs = ["japanese_ascii_verbalization.cc"],
    hdrs = ["japanese_ascii_verbalization.h"],
    deps = [
        "//mecari:japanese_pron_and_lex_accent",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/strings",
    ],
)

cc_library(
    name = "japanese_number_factorization",
    srcs = ["japanese_number_factorization.cc"],
    hdrs = ["japanese_number_factorization.h"],
    deps = ["@abseil-cpp//absl/types:span"],
)

cc_library(
    name = "japanese_number_verbalization",
    srcs = ["japanese_number_verbalization.cc"],
    hdrs = ["japanese_number_verbalization.h"],
    deps = [
        ":japanese_number_factorization",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:pron_type",
        "@abseil-cpp//absl/algorithm:container",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_builder",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
        "@abseil-cpp//absl/types:span",
        "@subako_nlp//subako_nlp/unicode:utf8_decode",
        "@subako_nlp//subako_nlp/unicode:utf8_encode",
    ],
)

cc_test(
    name = "japanese_number_verbalization_test",
    srcs = ["japanese_number_verbalization_test.cc"],
    deps = [
        ":japanese_number_verbalization",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:pron_type",
        "//mecari/testing:mecari_test_main",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/log",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings:string_view",
    ],
)

cc_library(
    name = "japanese_numeric_spans",
    srcs = ["japanese_numeric_spans.cc"],
    hdrs = ["japanese_numeric_spans.h"],
    deps = [
        ":japanese_number_factorization",
        ":japanese_number_verbalization",
        "//mecari:span",
        "//mecari:text",
        "//mecari:util",
        "//mecari/char_category:japanese_char_categories",
        "@abseil-cpp//absl/algorithm:container",
        "@abseil-cpp//absl/container:fixed_array",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
        "@abseil-cpp//absl/types:span",
        "@subako_nlp//subako_nlp/text_matchers",
        "@subako_nlp//subako_nlp/text_matchers:text_matchers_unicode",
        "@subako_nlp//subako_nlp/unicode:utf8_encode",
    ],
)

cc_test(
    name = "japanese_numeric_spans_test",
    srcs = ["japanese_numeric_spans_test.cc"],
    deps = [
        ":japanese_numeric_spans",
        "//mecari:text",
        "//mecari/testing:mecari_test_main",
        "@abseil-cpp//absl/log:check",
        "@abseil-cpp//absl/strings",
    ],
)

cc_library(
    name = "japanese_date_verbalization",
    srcs = ["japanese_date_verbalization.cc"],
    hdrs = ["japanese_date_verbalization.h"],
    deps = [
        ":japanese_number_verbalization",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:pron_type",
        "@abseil-cpp//absl/algorithm:container",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
        "@gloop//gloop/util/status:ret_check",
    ],
)

cc_test(
    name = "japanese_date_verbalization_test",
    srcs = ["japanese_date_verbalization_test.cc"],
    deps = [
        ":japanese_date_verbalization",
        "//mecari:pron_type",
        "//mecari/semiotic/testing:readings_matcher",
        "//mecari/testing:mecari_test_main",
    ],
)

cc_library(
    name = "japanese_fraction_verbalization",
    srcs = ["japanese_fraction_verbalization.cc"],
    hdrs = ["japanese_fraction_verbalization.h"],
    deps = [
        ":japanese_number_factorization",
        ":japanese_number_verbalization",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:pron_type",
        "@abseil-cpp//absl/algorithm:container",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_builder",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
    ],
)

cc_test(
    name = "japanese_fraction_verbalization_test",
    srcs = ["japanese_fraction_verbalization_test.cc"],
    deps = [
        ":japanese_fraction_verbalization",
        "//mecari:pron_type",
        "//mecari/testing:mecari_test_main",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
    ],
)

cc_library(
    name = "japanese_monetary_verbalization",
    srcs = ["japanese_monetary_verbalization.cc"],
    hdrs = ["japanese_monetary_verbalization.h"],
    deps = [
        ":japanese_ascii_verbalization",
        ":japanese_number_factorization",
        ":japanese_number_verbalization",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:pron_type",
        "//mecari/semiotic/japanese_monetary_data",
        "//mecari/semiotic/japanese_monetary_data:japanese_monetary_data_cc_fbs",
        "@abseil-cpp//absl/algorithm:container",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_builder",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
        "@abseil-cpp//absl/types:span",
        "@flatbuffers//:runtime_cc",
    ],
)

cc_test(
    name = "japanese_monetary_verbalization_test",
    srcs = ["japanese_monetary_verbalization_test.cc"],
    data = ["//mecari/semiotic/japanese_monetary_data:japanese_monetary_data.bin"],
    deps = [
        ":japanese_monetary_verbalization",
        "//mecari:filesystem",
        "//mecari:pron_type",
        "//mecari/semiotic/japanese_monetary_data",
        "//mecari/semiotic/japanese_monetary_data:japanese_monetary_data_cc_fbs",
        "//mecari/semiotic/testing:readings_matcher",
        "//mecari/testing:get_runfiles_dir",
        "//mecari/testing:mecari_test_main",
        "@abseil-cpp//absl/log:check",
        "@flatbuffers//:runtime_cc",
    ],
)

cc_library(
    name = "japanese_populate_numbers",
    hdrs = ["japanese_populate_numbers.h"],
    deps = [
        ":japanese_base_populator",
        ":japanese_number_factorization",
        ":japanese_number_verbalization",
        ":japanese_numeric_spans",
        ":japanese_semiotic_populator",
        ":japanese_semiotic_type",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:pron_type",
        "//mecari:span",
        "//mecari:text",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/log",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/strings:string_view",
        "@abseil-cpp//absl/types:span",
    ],
)

cc_test(
    name = "japanese_populate_numbers_test",
    srcs = ["japanese_populate_numbers_test.cc"],
    deps = [
        ":japanese_numeric_spans",
        ":japanese_populate_numbers",
        ":japanese_semiotic_populator",
        "//mecari:base_japanese_lattice",
        "//mecari:base_japanese_node",
        "//mecari:pron_type",
        "//mecari/testing:mecari_test_main",
    ],
)

cc_library(
    name = "japanese_populate_ratios",
    srcs = ["japanese_populate_ratios.cc"],
    hdrs = ["japanese_populate_ratios.h"],
    deps = [
        ":japanese_base_populator",
        ":japanese_numeric_spans",
        ":japanese_ratio_verbalization",
        ":japanese_semiotic_populator",
        ":japanese_semiotic_type",
        "//mecari:span",
        "@abseil-cpp//absl/log",
        "@abseil-cpp//absl/types:span",
        "@icu//icu4c/source/common:platform",
        "@subako_nlp//subako_nlp/text_matchers",
        "@subako_nlp//subako_nlp/text_matchers:text_matchers_unicode",
    ],
)

cc_test(
    name = "japanese_populate_ratios_test",
    srcs = ["japanese_populate_ratios_test.cc"],
    deps = [
        ":japanese_numeric_spans",
        ":japanese_populate_ratios",
        ":japanese_semiotic_populator",
        "//mecari:base_japanese_lattice",
        "//mecari:base_japanese_node",
        "//mecari:pron_type",
        "//mecari/testing:mecari_test_main",
    ],
)

cc_library(
    name = "japanese_populate_times",
    srcs = ["japanese_populate_times.cc"],
    hdrs = ["japanese_populate_times.h"],
    deps = [
        ":japanese_ascii_verbalization",
        ":japanese_base_populator",
        ":japanese_numeric_spans",
        ":japanese_semiotic_populator",
        ":japanese_semiotic_type",
        ":japanese_time_verbalization",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:span",
        "//mecari/char_category",
        "//mecari/char_category:char_category_enum",
        "//mecari/semiotic/time_zone_data",
        "@abseil-cpp//absl/algorithm:container",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/strings",
        "@abseil-cpp//absl/types:span",
        "@icu//icu4c/source/common:platform",
        "@subako_nlp//subako_nlp/text_matchers",
        "@subako_nlp//subako_nlp/text_matchers:text_matchers_unicode",
    ],
)

cc_test(
    name = "japanese_populate_times_test",
    srcs = ["japanese_populate_times_test.cc"],
    data = [
        "//mecari/semiotic/time_zone_data:time_zone_data_ja_jp.bin",
    ],
    deps = [
        ":japanese_numeric_spans",
        ":japanese_populate_times",
        ":japanese_semiotic_populator",
        "//mecari:base_japanese_lattice",
        "//mecari:base_japanese_node",
        "//mecari:filesystem",
        "//mecari:pron_type",
        "//mecari/semiotic/time_zone_data",
        "//mecari/semiotic/time_zone_data:time_zone_data_cc_fbs",
        "//mecari/testing:get_runfiles_dir",
        "//mecari/testing:mecari_test_main",
        "@abseil-cpp//absl/log:check",
        "@flatbuffers",
    ],
)

cc_library(
    name = "japanese_ratio_verbalization",
    srcs = ["japanese_ratio_verbalization.cc"],
    hdrs = ["japanese_ratio_verbalization.h"],
    deps = [
        ":japanese_number_factorization",
        ":japanese_number_verbalization",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:pron_type",
        "@abseil-cpp//absl/algorithm:container",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_builder",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
    ],
)

cc_test(
    name = "japanese_ratio_verbalization_test",
    srcs = ["japanese_ratio_verbalization_test.cc"],
    deps = [
        ":japanese_ratio_verbalization",
        "//mecari:pron_type",
        "//mecari/semiotic/testing:readings_matcher",
        "//mecari/testing:mecari_test_main",
    ],
)

cc_library(
    name = "japanese_semiotic_populator",
    hdrs = ["japanese_semiotic_populator.h"],
    deps = [
        ":japanese_semiotic_type",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:japanese_text_analysis",
        "//mecari:pron_type",
        "//mecari:span",
        "//mecari:text",
        "@abseil-cpp//absl/container:flat_hash_set",
        "@abseil-cpp//absl/strings",
        "@abseil-cpp//absl/types:span",
    ],
)

cc_library(
    name = "japanese_populate_dates",
    srcs = ["japanese_populate_dates.cc"],
    hdrs = ["japanese_populate_dates.h"],
    deps = [
        ":japanese_base_populator",
        ":japanese_date_verbalization",
        ":japanese_number_factorization",
        ":japanese_number_verbalization",
        ":japanese_numeric_spans",
        ":japanese_semiotic_populator",
        ":japanese_semiotic_type",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:span",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/log",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/strings",
        "@abseil-cpp//absl/types:source_location",
        "@abseil-cpp//absl/types:span",
        "@icu//icu4c/source/common:platform",
        "@subako_nlp//subako_nlp/text_matchers",
    ],
)

cc_test(
    name = "japanese_populate_dates_test",
    srcs = ["japanese_populate_dates_test.cc"],
    deps = [
        ":japanese_numeric_spans",
        ":japanese_populate_dates",
        ":japanese_semiotic_populator",
        "//mecari:base_japanese_lattice",
        "//mecari:base_japanese_node",
        "//mecari:pron_type",
        "//mecari/testing:mecari_test_main",
    ],
)

cc_library(
    name = "japanese_populate_fractions",
    srcs = ["japanese_populate_fractions.cc"],
    hdrs = ["japanese_populate_fractions.h"],
    deps = [
        ":japanese_base_populator",
        ":japanese_fraction_verbalization",
        ":japanese_number_verbalization",
        ":japanese_numeric_spans",
        ":japanese_semiotic_populator",
        ":japanese_semiotic_type",
        ":vulgar_fraction_data",
        "//mecari:span",
        "@abseil-cpp//absl/log",
        "@abseil-cpp//absl/strings:string_view",
        "@abseil-cpp//absl/types:span",
        "@subako_nlp//subako_nlp/text_matchers",
    ],
)

cc_test(
    name = "japanese_populate_fractions_test",
    srcs = ["japanese_populate_fractions_test.cc"],
    deps = [
        ":japanese_numeric_spans",
        ":japanese_populate_fractions",
        ":japanese_semiotic_populator",
        "//mecari:base_japanese_lattice",
        "//mecari:base_japanese_node",
        "//mecari:pron_type",
        "//mecari/testing:mecari_test_main",
    ],
)

cc_library(
    name = "japanese_populate_money",
    srcs = ["japanese_populate_money.cc"],
    hdrs = ["japanese_populate_money.h"],
    deps = [
        ":japanese_base_populator",
        ":japanese_monetary_verbalization",
        ":japanese_number_factorization",
        ":japanese_number_verbalization",
        ":japanese_numeric_spans",
        ":japanese_semiotic_populator",
        ":japanese_semiotic_type",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:span",
        "//mecari:text",
        "//mecari/char_category",
        "//mecari/char_category:char_category_enum",
        "//mecari/semiotic/japanese_monetary_data",
        "//mecari/semiotic/japanese_monetary_data:japanese_monetary_data_cc_fbs",
        "@abseil-cpp//absl/algorithm:container",
        "@abseil-cpp//absl/base:no_destructor",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/log",
        "@abseil-cpp//absl/strings",
        "@abseil-cpp//absl/types:source_location",
        "@abseil-cpp//absl/types:span",
        "@subako_nlp//subako_nlp/text_matchers",
    ],
)

cc_test(
    name = "japanese_populate_money_test",
    srcs = ["japanese_populate_money_test.cc"],
    data = ["//mecari/semiotic/japanese_monetary_data:japanese_monetary_data.bin"],
    deps = [
        ":japanese_numeric_spans",
        ":japanese_populate_money",
        ":japanese_semiotic_populator",
        "//mecari:base_japanese_lattice",
        "//mecari:base_japanese_node",
        "//mecari:filesystem",
        "//mecari:pron_type",
        "//mecari/semiotic/japanese_monetary_data",
        "//mecari/semiotic/japanese_monetary_data:japanese_monetary_data_cc_fbs",
        "//mecari/testing:get_runfiles_dir",
        "//mecari/testing:mecari_test_main",
        "@abseil-cpp//absl/log:check",
        "@flatbuffers//:runtime_cc",
    ],
)

cc_library(
    name = "japanese_time_verbalization",
    srcs = ["japanese_time_verbalization.cc"],
    hdrs = ["japanese_time_verbalization.h"],
    deps = [
        ":japanese_ascii_verbalization",
        ":japanese_number_verbalization",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:pron_type",
        "//mecari/semiotic/time_zone_data",
        "@abseil-cpp//absl/algorithm:container",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_builder",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@gloop//gloop/util/gtl:value_or_die",
    ],
)

cc_test(
    name = "japanese_time_verbalization_test",
    srcs = ["japanese_time_verbalization_test.cc"],
    deps = [
        ":japanese_time_verbalization",
        "//mecari:pron_type",
        "//mecari/semiotic/testing:readings_matcher",
        "//mecari/semiotic/time_zone_data",
        "//mecari/testing:mecari_test_main",
        "@abseil-cpp//absl/status:status_macros",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
    ],
)

cc_library(
    name = "vulgar_fraction_data",
    srcs = ["vulgar_fraction_data.cc"],
    hdrs = ["vulgar_fraction_data.h"],
    deps = ["@abseil-cpp//absl/strings"],
)

cc_library(
    name = "japanese_base_populator",
    hdrs = ["japanese_base_populator.h"],
    deps = [
        ":japanese_semiotic_populator",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:japanese_text_analysis",
        "//mecari:pron_type",
        "//mecari:text",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_builder",
        "@abseil-cpp//absl/status:statusor",
        "@subako_nlp//subako_nlp/text_matchers",
    ],
)

cc_library(
    name = "japanese_base_prefixed_digits_verbalization",
    srcs = ["japanese_base_prefixed_digits_verbalization.cc"],
    hdrs = ["japanese_base_prefixed_digits_verbalization.h"],
    deps = [
        ":japanese_ascii_verbalization",
        ":japanese_number_verbalization",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:pron_type",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/status",
        "@abseil-cpp//absl/status:status_builder",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
    ],
)

cc_library(
    name = "japanese_populate_base_prefixed_digits",
    srcs = ["japanese_populate_base_prefixed_digits.cc"],
    hdrs = ["japanese_populate_base_prefixed_digits.h"],
    deps = [
        ":japanese_base_populator",
        ":japanese_base_prefixed_digits_verbalization",
        ":japanese_numeric_spans",
        ":japanese_semiotic_populator",
        ":japanese_semiotic_type",
        "//mecari:japanese_pron_and_lex_accent",
        "//mecari:span",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/log",
        "@abseil-cpp//absl/status:statusor",
        "@abseil-cpp//absl/strings",
        "@abseil-cpp//absl/types:span",
        "@subako_nlp//subako_nlp/text_matchers",
    ],
)

cc_test(
    name = "japanese_base_prefixed_digits_verbalization_test",
    srcs = ["japanese_base_prefixed_digits_verbalization_test.cc"],
    deps = [
        ":japanese_base_prefixed_digits_verbalization",
        ":japanese_number_verbalization",
        "//mecari:pron_type",
        "//mecari/semiotic/testing:readings_matcher",
        "//mecari/testing:mecari_test_main",
    ],
)

cc_test(
    name = "vulgar_fraction_data_test",
    srcs = ["vulgar_fraction_data_test.cc"],
    deps = [
        ":vulgar_fraction_data",
        "//mecari/testing:mecari_test_main",
        "@abseil-cpp//absl/strings:string_view",
    ],
)

cc_test(
    name = "japanese_populate_base_prefixed_digits_test",
    srcs = ["japanese_populate_base_prefixed_digits_test.cc"],
    deps = [
        ":japanese_numeric_spans",
        ":japanese_populate_base_prefixed_digits",
        ":japanese_semiotic_populator",
        "//mecari:base_japanese_lattice",
        "//mecari:base_japanese_node",
        "//mecari:pron_type",
        "//mecari/testing:mecari_test_main",
    ],
)

genrule(
    name = "confident_tlds_txt",
    srcs = [
        "data/confident_non_cc_tlds.txt",
        "data/confident_cc_tlds.txt",
    ],
    outs = ["confident_tlds.txt"],
    cmd = "cat $(SRCS) | LC_ALL=C sed -r 's/^[a-z]+/&\\n\\U&/g' > $@",
)

# Marisa v0.2.6 trie of confident TLDs
build_marisa_dictionary(
    name = "confident_tlds_trie_bin",
    srcs = [":confident_tlds.txt"],
    out = "confident_tlds_trie.bin",
    num_tries = 1,
)

cc_embed_data(
    name = "confident_tlds_trie_bin_embedded",
    srcs = [":confident_tlds_trie.bin"],
    outs = [
        "confident_tlds_trie_bin_embedded.cc",
        "confident_tlds_trie_bin_embedded.h",
        "confident_tlds_trie_bin_embedded.o",
    ],
    embedopts = [
        "--namespace=mecari",
        "--align=8",
    ],
)

cc_library(
    name = "url_matcher",
    srcs = ["url_matcher.cc"],
    hdrs = ["url_matcher.h"],
    deps = [
        ":confident_tlds_trie_bin_embedded",
        "//mecari:text",
        "@abseil-cpp//absl/algorithm:container",
        "@abseil-cpp//absl/container:inlined_vector",
        "@abseil-cpp//absl/strings",
        "@icu//icu4c/source/common:platform",
        "@marisa-trie//:marisa-trie",
        "@subako_nlp//subako_nlp/text_matchers",
        "@subako_nlp//subako_nlp/text_matchers:text_matchers_unicode",
    ],
)

cc_test(
    name = "url_matcher_test",
    size = "small",
    srcs = ["url_matcher_test.cc"],
    deps = [
        ":url_matcher",
        "//mecari:text",
        "//mecari/testing:mecari_test_main",
        "@abseil-cpp//absl/strings:string_view",
    ],
)
