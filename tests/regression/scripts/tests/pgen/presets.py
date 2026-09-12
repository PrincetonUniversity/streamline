## @file
## Input-preset regression test definition and validation helpers.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import subprocess

import numpy as np

from scripts import coverage_manifest
from scripts.utils import regression_logging
from scripts.utils import streamline


RESULTS: list[tuple[str, bool]] = []
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    RESULTS.clear()
    streamline.clean_runtime_dirs()
    for preset in sorted(coverage_manifest.preset_inventory()):
        streamline.apply_input_preset(preset)
        streamline.build()
        streamline.save_built_executable(_variant_name(preset))


def _variant_name(preset: str) -> str:
    return f"preset_{preset}"


def run() -> None:
    for preset in sorted(coverage_manifest.preset_inventory()):
        streamline.apply_input_preset(preset)
        try:
            output_prefix = streamline.output_prefix(f"preset_{preset}")
            output = streamline.run_binary(
                "--max-steps",
                "10",
                "--final-time",
                "1.0e30",
                "--output-interval",
                "0",
                "--output-prefix",
                str(output_prefix),
                executable=streamline.variant_executable(_variant_name(preset)),
            )
            output_index = streamline.latest_output_index(output_prefix)
            output_path = streamline.output_path(output_prefix, output_index)
            contract = streamline.validate_hdf5_contract(output_path)
            conserved, _, _ = streamline.stitched_conserved(output_prefix, output_index)
            completed_step = int(
                streamline.h5_attribute(output_prefix, output_index, "step")
            )
            problem = str(
                streamline.h5_attribute(output_prefix, output_index, "problem")
            )
            passed = bool(
                "completed step=10" in output
                and completed_step == 10
                and problem == coverage_manifest.expected_problem_name(preset)
                and contract["block_count"] > 0
                and np.all(np.isfinite(conserved))
                and np.all(conserved[0] > 0.0)
            )
        except subprocess.CalledProcessError:
            passed = False
        RESULTS.append((preset, passed))
        if passed:
            LOG.info(
                "preset smoke passed preset=%s problem=%s completed_steps=%d",
                preset,
                problem,
                completed_step,
            )
        else:
            LOG.error("preset compile/evolution smoke failed for preset=%s", preset)


def analyze() -> bool:
    return all(passed for _, passed in RESULTS)
## @endcond
