# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""Keihan (Kansai) pitch-accent analysis with Mecari, from Python.

`analyze` runs `mecari_analyze_main` (Keihan-type analysis, LTSV output with the
`low_onset` and `pitch` columns) as a subprocess and returns one dict per token.
"""
from __future__ import annotations

import os
import subprocess

__all__ = ["MODES", "MecariKeihanError", "analyze", "parse_ltsv"]

# `mecari_analyze_main --keihan_mode` values.
MODES = ("converter", "two_stage", "rules")
BINARY_ENV = "MECARI_BIN"
MODEL_ENV = "KEIHAN_PUBLIC_MODEL"
ACCENT_MODEL_ENV = "KEIHAN_ACCENT_MODEL"
# Keihan-type columns, set to "" on tokens without an accented part.
KEIHAN_FIELDS = ("low_onset", "pitch")
# How much of the CLI's stderr goes into an error message.
_STDERR_TAIL = 2000


class MecariKeihanError(RuntimeError):
    """A path is not set or not found, or `mecari_analyze_main` failed or timed out."""


def _lines(text: str) -> list[str]:
    """Lines of `text` split on newlines (LF, CRLF or CR) only.

    Unlike `str.splitlines()`, characters such as \\x0c and U+2028 stay in the
    line, as `mecari_analyze_main` reads lines.
    """
    return text.replace("\r\n", "\n").replace("\r", "\n").split("\n")


def parse_ltsv(output: str) -> list[dict]:
    """Parses `mecari_analyze_main --output_format=ltsv` output.

    One dict per token with the LTSV fields as strings, plus `sentence` (the
    0-based index of the sentence; sentences end with a blank line). Every blank
    line ends one sentence, so a sentence without tokens (written as a lone
    blank line) still takes an index. `low_onset` and `pitch` are "" for tokens
    without them (such as `sil-*`). Raises ValueError on a field without `:`.
    """
    tokens: list[dict] = []
    sentence = 0
    lines = _lines(output)
    if lines and lines[-1] == "":
        lines.pop()  # the "" after the final newline is not a line
    for lineno, line in enumerate(lines, start=1):
        if not line.strip():
            sentence += 1
            continue
        token: dict = {"sentence": sentence}
        for field in line.split("\t"):
            key, sep, value = field.partition(":")
            if not sep or not key:
                raise ValueError(f"LTSV line {lineno}: field without 'key:': {field!r}")
            token[key] = value
        for key in KEIHAN_FIELDS:
            token.setdefault(key, "")
        tokens.append(token)
    return tokens


def _path(value: str | None, env: str, what: str) -> str:
    """`value`, or else the environment variable `env`; it must be a file."""
    source = "argument"
    if not value:
        value, source = os.environ.get(env, ""), f"environment variable {env}"
    if not value:
        raise MecariKeihanError(f"{what} is not set: pass it as an argument or set {env}")
    if not os.path.isfile(value):
        raise MecariKeihanError(f"{what} not found: {value} (from {source})")
    # Absolute, so that subprocess runs this file and does not search PATH.
    return os.path.abspath(value)


def analyze(text: str, *, mode: str = "converter", binary: str | None = None,
            model: str | None = None, accent_model: str | None = None,
            timeout: float | None = None) -> list[dict]:
    """Keihan-type analysis of `text` (one sentence per line; blank lines are skipped).

    Args:
      mode: "converter" (the learned Tokyo-to-Keihan converter; default),
        "two_stage" (the Keihan-type model `accent_model`) or "rules" (the B2
        rule table), as `mecari_analyze_main --keihan_mode`.
      binary: `mecari_analyze_main` (default: $MECARI_BIN).
      model: the Tokyo-type pitch-accent model, such as the public
        `mecari_prons_pitch.bin` (default: $KEIHAN_PUBLIC_MODEL).
      accent_model: the Keihan-type model, for mode="two_stage" only (default:
        $KEIHAN_ACCENT_MODEL).
      timeout: seconds to wait for the CLI (default: no limit). The CLI loads
        the model on every call, so pass many lines in one call.

    Returns:
      One dict per token (`parse_ltsv`), with `low_onset` ("true"/"false") and
      `pitch` (H/L per mora); space-separated per pron part when a token has
      several.

    Raises:
      ValueError: bad `mode`, or `accent_model` without mode="two_stage".
      MecariKeihanError: a path is not set or not found, or the CLI failed or
        timed out.
    """
    if mode not in MODES:
        raise ValueError(f"mode must be one of {', '.join(MODES)}: {mode!r}")
    if accent_model and mode != "two_stage":
        raise ValueError(f"accent_model is only for mode='two_stage' (mode={mode!r})")
    binary = _path(binary, BINARY_ENV, "mecari_analyze_main binary")
    model = _path(model, MODEL_ENV, "Tokyo-type pitch-accent model file")
    args = [binary, f"--model={model}", f"--keihan_mode={mode}", "--input_format=plain",
            "--output_format=ltsv", "--output_keihan_fields=true"]
    if mode == "two_stage":
        accent_model = _path(accent_model, ACCENT_MODEL_ENV, "Keihan-type accent model file")
        args.append(f"--keihan_accent_model={accent_model}")

    lines = [line for line in _lines(text) if line.strip()]
    if not lines:
        return []
    env = dict(os.environ)
    runfiles = binary + ".runfiles"
    if "RUNFILES_DIR" not in env and os.path.isdir(runfiles):
        env["RUNFILES_DIR"] = runfiles
    try:
        proc = subprocess.run(args, input=("\n".join(lines) + "\n").encode("utf-8"),
                              capture_output=True, env=env, check=False, timeout=timeout)
    except subprocess.TimeoutExpired as e:
        raise MecariKeihanError(
            f"mecari_analyze_main timed out after {timeout} s: {' '.join(args)}") from e
    except OSError as e:
        raise MecariKeihanError(f"cannot run {binary}: {e}") from e
    if proc.returncode != 0:
        stderr = proc.stderr.decode("utf-8", errors="replace").strip()
        raise MecariKeihanError(
            f"mecari_analyze_main failed with exit status {proc.returncode}: "
            f"{' '.join(args)}\n{stderr[-_STDERR_TAIL:]}")
    return parse_ltsv(proc.stdout.decode("utf-8"))
