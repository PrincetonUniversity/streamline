"""Long-duration uniform-flow preservation regression."""

## @file
## Long-duration uniform-flow preservation regression.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import math

import numpy as np

from scripts.utils import regression_logging
from scripts.utils import streamline


GAMMA = 5.0 / 3.0
SOUND_SPEED = math.sqrt(GAMMA)
FINAL_TIME = 2.0 / SOUND_SPEED
VELOCITIES = {"stationary": 0.0, "advecting": 1.0e-3 * SOUND_SPEED}
SOLVERS = ("hllc", "llf")
MAX_ABS_DRIFT = 2.0e-13
PASSED = False
LOG = regression_logging.get_logger(__name__)


def _configure(solver: str, velocity: float) -> None:
    streamline.apply_input_preset("uniform")
    streamline.set_setting("STREAM_DIM", "2")
    streamline.set_setting("SIM_NX1", "32")
    streamline.set_setting("SIM_NX2", "32")
    streamline.set_setting("SIM_NX3", "1")
    streamline.set_setting("BLOCK_NX1", "16")
    streamline.set_setting("BLOCK_NX2", "16")
    streamline.set_setting("BLOCK_NX3", "1")
    streamline.set_setting("FLUX_SOLVER", solver)
    definitions = f"-DUNIFORM_V1={velocity:.17g} -DUNIFORM_V2=0.0 -DUNIFORM_V3=0.0"
    streamline.restore_settings_text(
        streamline.upsert_setting(
            streamline.read_settings_text(), "EXTRA_DEFS", definitions
        )
    )


def _variant_name(solver: str, label: str) -> str:
    return f"uniform_{solver}_{label}"


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()
    for solver in SOLVERS:
        for label, velocity in VELOCITIES.items():
            _configure(solver, velocity)
            streamline.build()
            streamline.save_built_executable(_variant_name(solver, label))


def run() -> None:
    global PASSED
    PASSED = True
    for solver in SOLVERS:
        for label, velocity in VELOCITIES.items():
            _configure(solver, velocity)
            prefix = streamline.output_prefix(f"uniform_{solver}_{label}")
            streamline.run_binary(
                "--final-time",
                str(FINAL_TIME),
                "--output-interval",
                "0",
                "--x1-boundary",
                "periodic",
                "--x2-boundary",
                "periodic",
                "--output-prefix",
                str(prefix),
                executable=streamline.variant_executable(_variant_name(solver, label)),
            )
            final_index = streamline.latest_output_index(prefix)
            initial, initial_lower, initial_upper = streamline.stitched_conserved(prefix, 0)
            final, lower, upper = streamline.stitched_conserved(prefix, final_index)
            drift = streamline.max_abs_diff(initial, final)
            conserved_sum_drift = float(
                np.max(np.abs(np.sum(final, axis=(1, 2, 3)) - np.sum(initial, axis=(1, 2, 3))))
            )
            completed_time = float(streamline.h5_attribute(prefix, final_index, "time"))
            completed_steps = int(streamline.h5_attribute(prefix, final_index, "step"))
            case_passed = bool(
                completed_steps >= 10
                and math.isclose(completed_time, FINAL_TIME, rel_tol=0.0, abs_tol=1.0e-12)
                and initial_lower == lower
                and initial_upper == upper
                and drift <= MAX_ABS_DRIFT
                and conserved_sum_drift <= MAX_ABS_DRIFT
                and np.all(np.isfinite(final))
            )
            LOG.info(
                "uniform solver=%s case=%s velocity=%0.6e crossings=2 steps=%d "
                "max_drift=%0.3e conserved_sum_drift=%0.3e",
                solver,
                label,
                velocity,
                completed_steps,
                drift,
                conserved_sum_drift,
            )
            PASSED = PASSED and case_passed


def analyze() -> bool:
    return PASSED


## @endcond
