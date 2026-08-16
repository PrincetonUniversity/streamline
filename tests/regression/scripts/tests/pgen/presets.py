## @file
## Input-preset regression test definition and validation helpers.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import subprocess

from scripts import coverage_manifest
from scripts.utils import regression_logging
from scripts.utils import streamline


RESULTS: list[tuple[str, bool]] = []
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    RESULTS.clear()
    streamline.clean_runtime_dirs()
    for preset in coverage_manifest.preset_inventory():
        streamline.apply_input_preset(preset)
        streamline.build()
        streamline.save_built_executable(_variant_name(preset))


def _variant_name(preset: str) -> str:
    return f"preset_{preset}"


def run() -> None:
    for preset in coverage_manifest.preset_inventory():
        streamline.apply_input_preset(preset)
        try:
            output = streamline.run_binary(
                "--self-test",
                executable=streamline.variant_executable(_variant_name(preset)),
            )
            passed = "self-test: PASS" in output
        except subprocess.CalledProcessError:
            passed = False
        RESULTS.append((preset, passed))
        if passed:
            LOG.info("self-test passed for preset=%s", preset)
        else:
            LOG.error("self-test failed for preset=%s", preset)


def analyze() -> bool:
    return all(passed for _, passed in RESULTS)
## @endcond
