"""Quantitative spherical-blast symmetry and scaling regression."""

## @file
## Quantitative spherical-blast symmetry and scaling regression.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import math

import numpy as np

from scripts.utils import regression_logging
from scripts.utils import streamline


RESOLUTIONS = (64, 128)
TIMES = (0.04, 0.08)
MAX_RELATIVE_CONSERVATION_DRIFT = 1.0e-10
MAX_RELATIVE_ASYMMETRY = 1.0e-10
MAX_SCALING_ERROR = 0.08
MAX_RESOLUTION_RADIUS_DIFFERENCE = 0.02
PASSED = False
LOG = regression_logging.get_logger(__name__)


def _configure(resolution: int) -> None:
    streamline.apply_input_preset("blast")
    streamline.set_setting("SIM_NX1", str(resolution))
    streamline.set_setting("SIM_NX2", str(resolution))
    streamline.set_setting("SIM_NX3", "1")
    streamline.set_setting("BLOCK_NX1", str(resolution // 2))
    streamline.set_setting("BLOCK_NX2", str(resolution // 2))
    streamline.set_setting("BLOCK_NX3", "1")
    streamline.set_setting("FLUX_SOLVER", "hllc")


def _variant_name(resolution: int) -> str:
    return f"blast_{resolution}"


def _shock_radius(density: np.ndarray) -> float:
    ny, nx = density.shape
    x = (np.arange(nx, dtype=float) + 0.5) / nx - 0.5
    y = (np.arange(ny, dtype=float) + 0.5) / ny - 0.5
    radius = np.sqrt(y[:, None] ** 2 + x[None, :] ** 2)
    shocked = density > 1.02
    if not np.any(shocked):
        return 0.0
    return float(np.max(radius[shocked]))


def _relative_asymmetry(density: np.ndarray) -> float:
    span = float(np.ptp(density))
    if span <= 0.0:
        return float("inf")
    differences = (
        np.max(np.abs(density - density.T)),
        np.max(np.abs(density - density[::-1, :])),
        np.max(np.abs(density - density[:, ::-1])),
    )
    return float(max(differences) / span)


def _relative_sum_drift(initial: np.ndarray, final: np.ndarray, variable: int) -> float:
    initial_sum = float(np.sum(initial[variable]))
    final_sum = float(np.sum(final[variable]))
    return abs(final_sum - initial_sum) / max(abs(initial_sum), 1.0)


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()
    for resolution in RESOLUTIONS:
        _configure(resolution)
        streamline.build()
        streamline.save_built_executable(_variant_name(resolution))


def run() -> None:
    global PASSED
    PASSED = True
    radii: dict[tuple[int, float], float] = {}
    for resolution in RESOLUTIONS:
        _configure(resolution)
        executable = streamline.variant_executable(_variant_name(resolution))
        for final_time in TIMES:
            prefix = streamline.output_prefix(f"blast_{resolution}_{final_time:.2f}")
            streamline.run_binary(
                "--final-time",
                str(final_time),
                "--output-interval",
                "0",
                "--output-prefix",
                str(prefix),
                executable=executable,
            )
            final_index = streamline.latest_output_index(prefix)
            initial, _, _ = streamline.stitched_conserved(prefix, 0)
            final, _, _ = streamline.stitched_conserved(prefix, final_index)
            density, _, pressure = streamline.primitive_fields(final)
            density_2d = density[0]
            radius = _shock_radius(density_2d)
            asymmetry = _relative_asymmetry(density_2d)
            mass_drift = _relative_sum_drift(initial, final, 0)
            energy_drift = _relative_sum_drift(initial, final, -1)
            radii[(resolution, final_time)] = radius
            case_passed = bool(
                np.all(np.isfinite(final))
                and np.all(density > 0.0)
                and np.all(pressure > 0.0)
                and radius > 0.1
                and asymmetry <= MAX_RELATIVE_ASYMMETRY
                and mass_drift <= MAX_RELATIVE_CONSERVATION_DRIFT
                and energy_drift <= MAX_RELATIVE_CONSERVATION_DRIFT
            )
            LOG.info(
                "blast resolution=%d time=%0.3f shock_radius=%0.5f "
                "relative_asymmetry=%0.3e mass_drift=%0.3e energy_drift=%0.3e",
                resolution,
                final_time,
                radius,
                asymmetry,
                mass_drift,
                energy_drift,
            )
            PASSED = PASSED and case_passed

    expected_ratio = math.sqrt(TIMES[1] / TIMES[0])
    for resolution in RESOLUTIONS:
        measured_ratio = radii[(resolution, TIMES[1])] / radii[(resolution, TIMES[0])]
        scaling_error = abs(measured_ratio - expected_ratio) / expected_ratio
        LOG.info(
            "blast resolution=%d radius_ratio=%0.5f expected_2d_sedov_ratio=%0.5f "
            "relative_error=%0.3e",
            resolution,
            measured_ratio,
            expected_ratio,
            scaling_error,
        )
        PASSED = PASSED and scaling_error <= MAX_SCALING_ERROR

    for final_time in TIMES:
        radius_difference = abs(
            radii[(RESOLUTIONS[1], final_time)] - radii[(RESOLUTIONS[0], final_time)]
        )
        LOG.info(
            "blast resolution comparison time=%0.3f radius_difference=%0.5f",
            final_time,
            radius_difference,
        )
        PASSED = PASSED and radius_difference <= MAX_RESOLUTION_RADIUS_DIFFERENCE


def analyze() -> bool:
    return PASSED


## @endcond
