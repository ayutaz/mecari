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

"""Starlark rule for building MARISA dictionaries."""

def _build_marisa_dictionary_impl(ctx):
    args = ctx.actions.args()
    args.add("--output", ctx.outputs.out)
    args.add("--num_tries", ctx.attr.num_tries)
    args.add("--cache_level", ctx.attr.cache_level)
    if ctx.attr.binary_tail:
        args.add("--binary_tail")
    args.add_all(ctx.files.srcs)
    ctx.actions.run(
        arguments = [args],
        inputs = ctx.files.srcs,
        outputs = [ctx.outputs.out],
        mnemonic = "MarisaBuildDictionary",
        progress_message = "Building Marisa dictionary {}".format(ctx.outputs.out.basename),
        executable = ctx.executable._tool,
    )
    return [DefaultInfo()]

build_marisa_dictionary = rule(
    implementation = _build_marisa_dictionary_impl,
    attrs = {
        "srcs": attr.label_list(
            mandatory = True,
            allow_files = True,
        ),
        "out": attr.output(
            mandatory = True,
        ),
        "num_tries": attr.int(
            default = 3,
        ),
        "cache_level": attr.int(
            default = 3,
            values = [1, 2, 3, 4, 5],
        ),
        "binary_tail": attr.bool(
            default = False,
        ),
        "_tool": attr.label(
            cfg = "exec",
            default = Label("//mecari/bazel:marisa_build_main"),
            executable = True,
        ),
    },
)
