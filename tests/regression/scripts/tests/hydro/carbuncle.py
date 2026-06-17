## @file
## Carbuncle instability regression test definition and analysis helpers.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import numpy as np

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False
FINAL_TIME = 0.03
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()


def run() -> None:
    global PASSED
    streamline.apply_input_preset("carbuncle")
    streamline.set_setting("FLUX_SOLVER", "hllc")
    streamline.build()
    output_prefix = streamline.output_prefix("carbuncle")
    streamline.run_binary(
        "--final-time",
        str(FINAL_TIME),
        "--x1-boundary",
        "outflow",
        "--x2-boundary",
        "periodic",
        "--output-prefix",
        str(output_prefix),
    )
    final_index = streamline.latest_output_index(output_prefix)
    conserved, _, _ = streamline.stitched_conserved(output_prefix, final_index)
    density = conserved[0, 0, :, :]
    mom1 = conserved[1, 0, :, :]
    mom2 = conserved[2, 0, :, :]
    energy = conserved[3, 0, :, :]
    velocity1 = mom1 / density
    velocity2 = mom2 / density
    pressure = np.maximum(
        (energy - 0.5 * density * (velocity1 * velocity1 + velocity2 * velocity2)) * (5.0 / 3.0 - 1.0),
        0.0,
    )

    x = (np.arange(density.shape[1], dtype=float) + 0.5) / density.shape[1]
    shock_window = (x >= 0.22) & (x <= 0.34)
    shock_slice = density[:, shock_window]
    mean_by_x = np.mean(shock_slice, axis=0, keepdims=True)
    planar_shock_variation = float(np.max(np.abs(shock_slice - mean_by_x)))
    transverse_density_spread = float(np.max(np.std(shock_slice, axis=0)))
    transverse_velocity_growth = float(np.max(np.abs(velocity2[:, shock_window])))
    LOG.info(
        "carbuncle metrics: min_pressure=%0.3e planar_variation=%0.3e transverse_density_spread=%0.3e transverse_velocity_growth=%0.3e",
        float(pressure.min()),
        planar_shock_variation,
        transverse_density_spread,
        transverse_velocity_growth,
    )

    PASSED = (
        pressure.min() > 0.0
        and planar_shock_variation < 1.0e-10
        and transverse_density_spread < 1.0e-11
        and transverse_velocity_growth < 0.03
    )


def analyze() -> bool:
    return PASSED
## @endcond
