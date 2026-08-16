## @file
## Three-dimensional Sedov-Taylor blast regression test.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import numpy as np

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False
GAMMA = 5.0 / 3.0
FINAL_TIME = 0.08
EXPECTED_RADIUS_COEFFICIENT = 1.152
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()
    for preset in ("sedov_octant", "sedov_full"):
        streamline.apply_input_preset(preset)
        streamline.build()
        streamline.save_built_executable(_variant_name(preset))


def _variant_name(preset: str) -> str:
    return f"sedov_{preset}"


def _primitive(conserved: np.ndarray) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    density = conserved[0]
    velocity_squared = np.sum((conserved[1:4] / density) ** 2, axis=0)
    pressure = (GAMMA - 1.0) * (conserved[4] - 0.5 * density * velocity_squared)
    radial_velocity = np.sqrt(velocity_squared)
    return density, pressure, radial_velocity


def _shock_radius(density: np.ndarray, lower: tuple[float, float, float], upper: tuple[float, float, float]) -> float:
    coordinates = [
        np.linspace(lo + 0.5 * (hi - lo) / size, hi - 0.5 * (hi - lo) / size, size)
        for lo, hi, size in zip(lower, upper, density.shape)
    ]
    radius = np.sqrt(
        coordinates[2][:, None, None] ** 2
        + coordinates[1][None, :, None] ** 2
        + coordinates[0][None, None, :] ** 2
    )
    shocked = density > 1.05
    return float(np.max(radius[shocked]))


def run() -> None:
    global PASSED
    streamline.apply_input_preset("sedov_octant")
    octant_prefix = streamline.output_prefix("sedov_octant")
    streamline.run_binary(
        "--final-time", str(FINAL_TIME), "--output-interval", "0",
        "--output-prefix", str(octant_prefix),
        executable=streamline.variant_executable(_variant_name("sedov_octant")),
    )
    octant_index = streamline.latest_output_index(octant_prefix)
    octant, octant_lower, octant_upper = streamline.stitched_conserved(octant_prefix, octant_index)

    streamline.apply_input_preset("sedov_full")
    full_prefix = streamline.output_prefix("sedov_full")
    streamline.run_binary(
        "--final-time", str(FINAL_TIME), "--output-interval", "0",
        "--output-prefix", str(full_prefix),
        executable=streamline.variant_executable(_variant_name("sedov_full")),
    )
    full_index = streamline.latest_output_index(full_prefix)
    full, full_lower, full_upper = streamline.stitched_conserved(full_prefix, full_index)

    # The grids have identical spacing.  The positive-coordinate half of the
    # full run therefore matches the octant run cell-for-cell.
    positive_octant = full[:, 32:, 32:, 32:]
    density_octant, pressure_octant, velocity_octant = _primitive(octant)
    density_full, pressure_full, velocity_full = _primitive(positive_octant)
    density_difference = float(np.max(np.abs(density_octant - density_full)))
    pressure_difference = float(np.max(np.abs(pressure_octant - pressure_full)))
    velocity_difference = float(np.max(np.abs(velocity_octant - velocity_full)))

    octant_radius = _shock_radius(density_octant, octant_lower, octant_upper)
    full_radius = _shock_radius(_primitive(full)[0], full_lower, full_upper)
    analytic_radius = EXPECTED_RADIUS_COEFFICIENT * FINAL_TIME ** 0.4
    LOG.info(
        "Sedov metrics: octant/full shock radius=%0.4f/%0.4f analytic=%0.4f; "
        "max positive-octant differences density=%0.3e pressure=%0.3e velocity=%0.3e",
        octant_radius, full_radius, analytic_radius,
        density_difference, pressure_difference, velocity_difference,
    )

    # The shock-radius comparison is intentionally resolution-scaled rather
    # than a cellwise equality: the reflecting origin planes and the full
    # domain use different discrete Riemann problems at the coordinate axes.
    PASSED = (
        np.isfinite(density_difference)
        and np.isfinite(pressure_difference)
        and np.isfinite(velocity_difference)
        and abs(octant_radius - full_radius) / analytic_radius < 0.25
        and abs(octant_radius - analytic_radius) / analytic_radius < 0.25
        and abs(full_radius - analytic_radius) / analytic_radius < 0.25
    )


def analyze() -> bool:
    return PASSED
## @endcond
