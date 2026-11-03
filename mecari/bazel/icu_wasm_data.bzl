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

"""Starlark rule for building an XZ-compressed ICU common data slice for WASM."""

def _build_icu_wasm_data_impl(ctx):
    dat_files = []
    seen = {}
    for dep in ctx.attr.icu_deps:
        info = dep[DefaultInfo]
        candidates = info.files.to_list() + info.default_runfiles.files.to_list()
        for f in candidates:
            if f.basename.endswith(".dat") and f.path not in seen:
                seen[f.path] = True
                dat_files.append(f)

    if not dat_files:
        fail("No ICU .dat files found in icu_deps for {}".format(ctx.label))

    args = ctx.actions.args()
    args.add("--output", ctx.outputs.out)
    args.add("--symbol_name", ctx.attr.symbol_name)
    args.add_all(dat_files)

    ctx.actions.run(
        arguments = [args],
        inputs = dat_files,
        outputs = [ctx.outputs.out],
        mnemonic = "MecariBuildIcuWasmData",
        progress_message = "Building Mecari WASM ICU data slice {}".format(
            ctx.outputs.out.basename,
        ),
        executable = ctx.executable._tool,
    )
    return [DefaultInfo(files = depset([ctx.outputs.out]))]

build_icu_wasm_data = rule(
    implementation = _build_icu_wasm_data_impl,
    attrs = {
        "icu_deps": attr.label_list(
            mandatory = True,
            allow_files = True,
        ),
        "out": attr.output(
            mandatory = True,
        ),
        "symbol_name": attr.string(
            default = "kEmbeddedIcuDataXz",
        ),
        "_tool": attr.label(
            cfg = "exec",
            default = Label("//mecari/bazel:icu_wasm_data_build_main"),
            executable = True,
        ),
    },
)
