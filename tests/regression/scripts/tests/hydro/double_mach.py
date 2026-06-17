## @file
## Double-Mach reflection regression test definition and analysis helpers.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import numpy as np

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False
FINAL_TIME = 0.2
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()


def run() -> None:
    global PASSED
    streamline.apply_input_preset("double_mach")
    streamline.set_setting("FLUX_SOLVER", "hllc")
    streamline.build()

    output_prefix = streamline.output_prefix("double_mach")
    output = streamline.run_binary(
        "--final-time",
        str(FINAL_TIME),
        "--output-interval",
        "0",
        "--output-prefix",
        str(output_prefix),
    )
    if "completed step=" not in output:
        LOG.error("double Mach run output did not report a completed step")
        PASSED = False
        return

    final_index = streamline.latest_output_index(output_prefix)
    conserved, _, _ = streamline.stitched_conserved(output_prefix, final_index)
    density = conserved[0, 0, :, :]
    mom1 = conserved[1, 0, :, :]
    mom2 = conserved[2, 0, :, :]
    energy = conserved[3, 0, :, :]
    velocity1 = mom1 / density
    velocity2 = mom2 / density
    pressure = np.maximum((energy - 0.5 * density * (velocity1**2 + velocity2**2)) * 0.4, 0.0)

    ny, nx = density.shape
    x = 4.0 * (np.arange(nx, dtype=float) + 0.5) / nx
    y = (np.arange(ny, dtype=float) + 0.5) / ny
    xx, yy = np.meshgrid(x, y)

    upper_right = (xx > 3.6) & (yy > 0.8)
    left_column = xx < 0.2
    wall_jet = (xx > 2.0) & (xx < 3.2) & (yy < 0.12)
    shock_band = (xx > 1.0) & (xx < 3.0) & (yy > 0.15) & (yy < 0.6)

    upper_right_density = float(np.mean(density[upper_right]))
    left_density = float(np.mean(density[left_column]))
    left_vx = float(np.mean(velocity1[left_column]))
    left_vy = float(np.mean(velocity2[left_column]))
    wall_jet_peak_density = float(np.max(density[wall_jet]))
    shock_band_peak_density = float(np.max(density[shock_band]))
    min_pressure = float(np.min(pressure))
    min_density = float(np.min(density))

    LOG.info(
        "double Mach metrics: min_density=%0.3e min_pressure=%0.3e upper_right_density=%0.3f left_density=%0.3f left_vx=%0.3f left_vy=%0.3f shock_band_peak_density=%0.3f wall_jet_peak_density=%0.3f",
        min_density,
        min_pressure,
        upper_right_density,
        left_density,
        left_vx,
        left_vy,
        shock_band_peak_density,
        wall_jet_peak_density,
    )

    PASSED = (
        min_density > 0.0
        and min_pressure > 0.0
        and abs(upper_right_density - 1.4) < 0.02
        and abs(left_density - 8.0) < 0.3
        and abs(left_vx - 7.14470958) < 0.35
        and abs(left_vy + 4.125) < 0.35
        and shock_band_peak_density > 10.0
        and wall_jet_peak_density > 9.0
    )


def analyze() -> bool:
    return PASSED
## @endcond
