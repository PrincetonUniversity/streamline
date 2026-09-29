"""One-dimensional linear-wave throughput benchmark."""

## @file
## One-dimensional linear-wave throughput benchmark.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import math
import re
import sys
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[2]
REGRESSION_ROOT = REPO_ROOT / "tests" / "regression"
if str(REGRESSION_ROOT) not in sys.path:
    sys.path.insert(0, str(REGRESSION_ROOT))

from scripts.utils import regression_logging  # noqa: E402
from scripts.utils import streamline  # noqa: E402
from metrics import write_metrics  # noqa: E402


GRID_SIZE = 128
BLOCK_SIZE = 64
GAMMA = 5.0 / 3.0
DOMAIN_LENGTH = 1.0
SOUND_CROSSINGS = 2.0
SOUND_SPEED = math.sqrt(GAMMA)
FINAL_TIME = SOUND_CROSSINGS * DOMAIN_LENGTH / SOUND_SPEED
MIN_ZONE_CYCLES_PER_RANK = 1.0e6
NUMBER = r"[-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?"
PERFORMANCE_PATTERN = re.compile(
    rf"elapsed-s:\s*(?P<elapsed>{NUMBER}),\s*"
    rf"zone-cycles/s:\s*(?P<zone_cycles>{NUMBER}),\s*"
    rf"zone-cycles/s/rank:\s*(?P<zone_cycles_per_rank>{NUMBER})"
)
COMPLETION_PATTERN = re.compile(
    rf"completed step=(?P<step>\d+)\s+time=(?P<time>{NUMBER})"
)
LOG = regression_logging.init_logger(regression_logging.STREAMLINE_LEVEL)


def configure() -> None:
    """Configure the standard linear wave for a one-dimensional run."""
    streamline.apply_input_preset("linear_wave")
    settings = {
        "STREAM_DIM": "1",
        "PROBLEM_AXIS": "x1",
        "SIM_NX1": str(GRID_SIZE),
        "SIM_NX2": "1",
        "SIM_NX3": "1",
        "BLOCK_NX1": str(BLOCK_SIZE),
        "BLOCK_NX2": "1",
        "BLOCK_NX3": "1",
        "TEND": f"{FINAL_TIME:.17g}",
        "FLUX_SOLVER": "hllc",
    }
    streamline.restore_settings_text(
        streamline.overlay_settings(streamline.read_settings_text(), settings)
    )


def main() -> int:
    """Build and run the benchmark, returning a shell-compatible status."""
    original_settings = streamline.read_settings_text()
    try:
        streamline.clean_runtime_dirs()
        configure()
        streamline.build()
        configure()
        output_prefix = streamline.output_prefix("linear_wave_1d_128")
        output = streamline.run_binary(
            "--final-time",
            f"{FINAL_TIME:.17g}",
            "--output-interval",
            "0",
            "--x1-boundary",
            "periodic",
            "--output-prefix",
            str(output_prefix),
        )
    finally:
        streamline.restore_settings_text(original_settings)

    performance_match = PERFORMANCE_PATTERN.search(output)
    completion_match = COMPLETION_PATTERN.search(output)
    if performance_match is None or completion_match is None:
        LOG.error("linear-wave benchmark did not report completion and throughput metrics")
        return 1

    elapsed = float(performance_match.group("elapsed"))
    zone_cycles = float(performance_match.group("zone_cycles"))
    zone_cycles_per_rank = float(performance_match.group("zone_cycles_per_rank"))
    completed_step = int(completion_match.group("step"))
    completed_time = float(completion_match.group("time"))
    LOG.info(
        "linear_wave_1d grid=%d block=%d crossings=%0.1f final_time=%0.9f "
        "steps=%d elapsed_s=%0.6f zone_cycles_per_s=%0.6e "
        "zone_cycles_per_s_per_rank=%0.6e",
        GRID_SIZE,
        BLOCK_SIZE,
        SOUND_CROSSINGS,
        FINAL_TIME,
        completed_step,
        elapsed,
        zone_cycles,
        zone_cycles_per_rank,
    )

    if completed_step <= 0 or not math.isclose(
        completed_time, FINAL_TIME, rel_tol=0.0, abs_tol=5.0e-6
    ):
        LOG.error(
            "linear-wave benchmark ended at step=%d time=%0.9f; expected time=%0.9f",
            completed_step,
            completed_time,
            FINAL_TIME,
        )
        return 1
    if zone_cycles_per_rank <= MIN_ZONE_CYCLES_PER_RANK:
        LOG.error(
            "linear-wave benchmark reached only %0.6e zone-cycles/s/rank; expected > %0.6e",
            zone_cycles_per_rank,
            MIN_ZONE_CYCLES_PER_RANK,
        )
        return 1
    write_metrics(
        "linear_wave_1d",
        grid=[GRID_SIZE, 1, 1],
        block=[BLOCK_SIZE, 1, 1],
        sound_crossings=SOUND_CROSSINGS,
        final_time=FINAL_TIME,
        steps=completed_step,
        elapsed_s=elapsed,
        zone_cycles_per_s=zone_cycles,
        zone_cycles_per_s_per_rank=zone_cycles_per_rank,
        mpi_ranks=1,
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

## @endcond
