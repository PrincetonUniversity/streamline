"""Command-line parsing success and failure regression checks."""

## @file
## Command-line parsing success and failure regression checks.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import subprocess

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()
    streamline.apply_input_preset("uniform")
    streamline.build()


def _rejects(arguments: tuple[str, ...], expected_message: str) -> bool:
    try:
        streamline.run_binary(*arguments)
    except subprocess.CalledProcessError as error:
        output = error.output or ""
        rejected = expected_message in output
        LOG.info(
            "CLI rejection args=%s expected=%r matched=%s output=%r",
            arguments,
            expected_message,
            rejected,
            output.strip(),
        )
        return rejected
    LOG.error("CLI unexpectedly accepted args=%s", arguments)
    return False


def run() -> None:
    global PASSED
    positive_prefix = streamline.output_prefix("cli_positive")
    positive_output = streamline.run_binary(
        "--max-steps",
        "0",
        "--x1-boundary",
        "reflecting",
        "--x2-boundary",
        "periodic",
        "--output-prefix",
        str(positive_prefix),
    )
    PASSED = "completed step=0" in positive_output
    PASSED = PASSED and _rejects(("--not-an-option",), "unknown option: --not-an-option")
    PASSED = PASSED and _rejects(("--final-time",), "missing value for option: --final-time")
    PASSED = PASSED and _rejects(("--x1-boundary", "invalid"), "unknown boundary: invalid")
    PASSED = PASSED and _rejects(("--max-steps", "not-an-integer"), "stoi")


def analyze() -> bool:
    return PASSED


## @endcond
