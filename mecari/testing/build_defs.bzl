# Copyright 2026 Google LLC.
# Modified 2026 by The Mecari Keihan fork contributors.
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

"""Build rules for generating test data."""

_JA_SUFFIX_WORD_VERBALIZER_DATA = "//mecari/testing:test_suffix_word_verbalizer_data.bin"
_JA_MONETARY_DATA = "//mecari/semiotic/japanese_monetary_data:japanese_monetary_data.bin"
_JA_TIME_ZONE_DATA = "//mecari/semiotic/time_zone_data:time_zone_data_ja_jp.bin"

_JA_POPULATOR_DEPS = [
    _JA_SUFFIX_WORD_VERBALIZER_DATA,
    _JA_MONETARY_DATA,
    _JA_TIME_ZONE_DATA,
]

_JA_POPULATOR_ARGS = [
    "--japanese_suffix_word_verbalizer_data_path '$(execpath " + _JA_SUFFIX_WORD_VERBALIZER_DATA + ")'",
    "--japanese_monetary_data_path '$(execpath " + _JA_MONETARY_DATA + ")'",
    "--japanese_time_zone_data_path '$(execpath " + _JA_TIME_ZONE_DATA + ")'",
]

def genrule_japanese_populator_only_model(name, dictionaries, out):
    tool = "//mecari:japanese_build_base_model_main"
    args = _JA_POPULATOR_ARGS + [
        "--dictionary " + ",".join(["$(execpath " + dic + ") " for dic in dictionaries]),
        "--output $@",
    ]
    native.genrule(
        name = name,
        srcs = dictionaries + _JA_POPULATOR_DEPS,
        outs = [out],
        cmd = 'RUNFILES_DIR="$$PWD/$(execpath ' + tool + ').runfiles" TEST_SRCDIR="$$PWD/$(execpath ' + tool + ').runfiles" $(execpath ' + tool + ") " + " ".join(args),
        tools = [tool],
        message = "Building a populator-only Japanese Mecari model",
    )

def genrule_japanese_linear_model(
        name,
        dictionaries,
        training_data,
        test_data = None,
        ja_accent_optimizer_arow_fobos_r = "1.0",
        ja_accent_optimizer_arow_fobos_c = "0.01",
        ja_accent_margin_bonus = "0.25",
        train_accent = True,
        ja_accent_system = None):
    """Trains a linear path + accent mecari model.

    Learns the segmentation, pronunciation, and pitch accents of the training data.

    In the full Mecari training pipeline, the corpora are re-segmented with a Mecab-type model
    before training. This does not happen here.

    Args:
        name: The model name. The model will be written to :${name}.model
        dictionaries: A list of LTSV dictionary paths.
        training_data: A list of training corpora.
        test_data: A list of test corpora.
        ja_accent_optimizer_arow_fobos_r: Pitch accents: parameter R for FOBOS+AROW
        ja_accent_optimizer_arow_fobos_c: Pitch accents: parameter c for FOBOS+AROW
        ja_accent_margin_bonus: Pitch accents: margin bonus for structured SVM
        train_accent: If false, trains a pron-only linear model instead
        ja_accent_system: Pitch accents: "tokyo" or "keihan". None keeps the
            trainer's default (Tokyo-type).
    """
    tool = "//mecari:mecari_train_main"
    feature_extractor_config = "//mecari:japanese_feature_extractor_config.textproto"
    if not test_data:
        test_data = training_data
    srcs = depset(
        dictionaries + _JA_POPULATOR_DEPS + [feature_extractor_config] + training_data,
        transitive = [depset(test_data)],
    )
    args = _JA_POPULATOR_ARGS + [
        "--training_data " + ",".join(["'$(execpath " + corpus + ")' " for corpus in training_data]),
        "--test_data " + ",".join(["'$(execpath " + corpus + ")' " for corpus in test_data]),
        "--dictionary " + ",".join(["'$(execpath " + dic + ")' " for dic in dictionaries]),
        "--ja_feature_extractor_config_path='$(execpath " + feature_extractor_config + ")'",
        "--model_prefix '$(RULEDIR)/" + name + "'",
    ]
    if not train_accent:
        args.append("--train_accent=false")
    else:
        if ja_accent_optimizer_arow_fobos_r:
            args.append("--ja_accent_optimizer_arow_fobos_r=" + ja_accent_optimizer_arow_fobos_r)
        if ja_accent_optimizer_arow_fobos_c:
            args.append("--ja_accent_optimizer_arow_fobos_c=" + ja_accent_optimizer_arow_fobos_c)
        if ja_accent_margin_bonus:
            args.append("--ja_accent_margin_bonus=" + ja_accent_margin_bonus)
        if ja_accent_system:
            args.append("--ja_accent_system=" + ja_accent_system)

    native.genrule(
        name = name,
        srcs = srcs,
        # `name + "_metadata.textproto"` changes on every run,
        # so we do not include it in outs.
        outs = [
            name + ".model",
            name + ".metrics",
            name + "_test.unknown_tokens",
            name + "_train.unknown_tokens",
            name + "_test.diff",
        ],
        cmd = 'RUNFILES_DIR="$$PWD/$(execpath ' + tool + ').runfiles" TEST_SRCDIR="$$PWD/$(execpath ' + tool + ').runfiles" $(execpath ' + tool + ") " + " ".join(args),
        tools = [tool],
        message = "Training a linear Japanese Mecari model",
    )
