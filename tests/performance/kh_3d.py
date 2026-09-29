"""128^3 three-dimensional Kelvin-Helmholtz throughput benchmark."""

## @file
## 128^3 three-dimensional Kelvin-Helmholtz throughput benchmark.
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
BLOCK_SIZE = 32
GAMMA = 5.0 / 3.0
KH_PRESSURE = 2.5
REFERENCE_DENSITY = 1.0
DOMAIN_LENGTH = 1.0
SOUND_CROSSINGS = 2.0
SOUND_SPEED = math.sqrt(GAMMA * KH_PRESSURE / REFERENCE_DENSITY)
FINAL_TIME = SOUND_CROSSINGS * DOMAIN_LENGTH / SOUND_SPEED
MIN_RUNTIME_SECONDS = 60.0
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
    """Configure the existing KH problem generator for the benchmark case."""
    streamline.apply_input_preset("kelvin_helmholtz")
    settings = {
        "STREAM_DIM": "3",
        "SIM_NX1": str(GRID_SIZE),
        "SIM_NX2": str(GRID_SIZE),
        "SIM_NX3": str(GRID_SIZE),
        "BLOCK_NX1": str(BLOCK_SIZE),
        "BLOCK_NX2": str(BLOCK_SIZE),
        "BLOCK_NX3": str(BLOCK_SIZE),
        "X3MIN": "0.0",
        "X3MAX": "1.0",
        "IX3_BC": "periodic",
        "OX3_BC": "periodic",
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
        output_prefix = streamline.output_prefix("kh_3d_128")
        output = streamline.run_binary(
            "--final-time",
            f"{FINAL_TIME:.17g}",
            "--output-interval",
            "0",
            "--x1-boundary",
            "periodic",
            "--x2-boundary",
            "periodic",
            "--x3-boundary",
            "periodic",
            "--output-prefix",
            str(output_prefix),
        )
    finally:
        streamline.restore_settings_text(original_settings)

    performance_match = PERFORMANCE_PATTERN.search(output)
    completion_match = COMPLETION_PATTERN.search(output)
    if performance_match is None or completion_match is None:
        LOG.error("KH benchmark did not report completion and throughput metrics")
        return 1

    elapsed = float(performance_match.group("elapsed"))
    zone_cycles = float(performance_match.group("zone_cycles"))
    zone_cycles_per_rank = float(performance_match.group("zone_cycles_per_rank"))
    completed_step = int(completion_match.group("step"))
    completed_time = float(completion_match.group("time"))
    LOG.info(
        "kh_3d grid=%dx%dx%d block=%dx%dx%d crossings=%0.1f final_time=%0.9f "
        "steps=%d elapsed_s=%0.3f zone_cycles_per_s=%0.6e "
        "zone_cycles_per_s_per_rank=%0.6e",
        GRID_SIZE,
        GRID_SIZE,
        GRID_SIZE,
        BLOCK_SIZE,
        BLOCK_SIZE,
        BLOCK_SIZE,
        SOUND_CROSSINGS,
        FINAL_TIME,
        completed_step,
        elapsed,
        zone_cycles,
        zone_cycles_per_rank,
    )

    if completed_step <= 0 or not math.isclose(
        completed_time, FINAL_TIME, rel_tol=0.0, abs_tol=2.0e-6
    ):
        LOG.error(
            "KH benchmark ended at step=%d time=%0.9f; expected time=%0.9f",
            completed_step,
            completed_time,
            FINAL_TIME,
        )
        return 1
    if elapsed < MIN_RUNTIME_SECONDS:
        LOG.error(
            "KH benchmark elapsed only %0.3f seconds; expected at least %0.1f",
            elapsed,
            MIN_RUNTIME_SECONDS,
        )
        return 1
    if zone_cycles_per_rank <= MIN_ZONE_CYCLES_PER_RANK:
        LOG.error(
            "KH benchmark reached only %0.6e zone-cycles/s/rank; expected > %0.6e",
            zone_cycles_per_rank,
            MIN_ZONE_CYCLES_PER_RANK,
        )
        return 1
    write_metrics(
        "kh_3d",
        grid=[GRID_SIZE, GRID_SIZE, GRID_SIZE],
        block=[BLOCK_SIZE, BLOCK_SIZE, BLOCK_SIZE],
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
