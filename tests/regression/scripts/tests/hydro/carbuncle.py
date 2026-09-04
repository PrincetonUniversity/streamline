## @file
## Carbuncle instability regression test definition and analysis helpers.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import numpy as np

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False
FINAL_TIME = 0.03
MIN_INITIAL_PRESSURE_SPREAD = 5.0e-3
LIMITS = {
    # Bounds are several times the seeded baselines at 256 x 64 while still
    # rejecting order-of-magnitude transverse growth.
    "hllc": {"planarity": 2.0e-3, "density_spread": 1.0e-3, "transverse_velocity": 1.0e-3},
    "llf": {"planarity": 2.0e-3, "density_spread": 1.0e-3, "transverse_velocity": 1.0e-3},
}
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()
    for solver in ("hllc", "llf"):
        streamline.apply_input_preset("carbuncle")
        streamline.set_setting("FLUX_SOLVER", solver)
        streamline.build()
        streamline.save_built_executable(_variant_name(solver))


def _variant_name(solver: str) -> str:
    return f"carbuncle_{solver}"


def _primitive_fields(conserved: np.ndarray) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    density = conserved[0, 0, :, :]
    velocity1 = conserved[1, 0, :, :] / density
    velocity2 = conserved[2, 0, :, :] / density
    pressure = (conserved[3, 0, :, :] - 0.5 * density * (velocity1 * velocity1 + velocity2 * velocity2)) * (
        5.0 / 3.0 - 1.0
    )
    return density, velocity2, pressure


def run() -> None:
    global PASSED
    PASSED = True
    for solver in ("hllc", "llf"):
        streamline.apply_input_preset("carbuncle")
        streamline.set_setting("FLUX_SOLVER", solver)
        output_prefix = streamline.output_prefix(f"carbuncle_{solver}")
        streamline.run_binary(
            "--final-time",
            str(FINAL_TIME),
            "--x1-boundary",
            "outflow",
            "--x2-boundary",
            "periodic",
            "--output-prefix",
            str(output_prefix),
            executable=streamline.variant_executable(_variant_name(solver)),
        )

        initial_conserved, _, _ = streamline.stitched_conserved(output_prefix, 0)
        _, _, initial_pressure = _primitive_fields(initial_conserved)
        initial_pressure_spread_by_x = np.ptp(initial_pressure, axis=0)
        seeded_column_count = int(np.count_nonzero(initial_pressure_spread_by_x >= MIN_INITIAL_PRESSURE_SPREAD))
        initial_pressure_spread = float(np.max(initial_pressure_spread_by_x))

        final_index = streamline.latest_output_index(output_prefix)
        conserved, _, _ = streamline.stitched_conserved(output_prefix, final_index)
        density, velocity2, pressure = _primitive_fields(conserved)

        x = (np.arange(density.shape[1], dtype=float) + 0.5) / density.shape[1]
        shock_window = (x >= 0.22) & (x <= 0.34)
        shock_slice = density[:, shock_window]
        mean_by_x = np.mean(shock_slice, axis=0, keepdims=True)
        planar_shock_variation = float(np.max(np.abs(shock_slice - mean_by_x)))
        transverse_density_spread = float(np.max(np.std(shock_slice, axis=0)))
        transverse_velocity_growth = float(np.max(np.abs(velocity2[:, shock_window])))
        finite_positive = bool(np.all(np.isfinite(conserved)) and np.all(pressure > 0.0))
        LOG.info(
            "carbuncle solver=%s seeded_columns=%d initial_pressure_spread=%0.3e "
            "min_pressure=%0.3e planar_variation=%0.3e "
            "transverse_density_spread=%0.3e transverse_velocity_growth=%0.3e",
            solver,
            seeded_column_count,
            initial_pressure_spread,
            float(pressure.min()),
            planar_shock_variation,
            transverse_density_spread,
            transverse_velocity_growth,
        )
        limits = LIMITS[solver]
        PASSED = PASSED and seeded_column_count == 1
        PASSED = PASSED and initial_pressure_spread >= MIN_INITIAL_PRESSURE_SPREAD
        PASSED = PASSED and finite_positive and planar_shock_variation < limits["planarity"]
        PASSED = PASSED and transverse_density_spread < limits["density_spread"]
        PASSED = PASSED and transverse_velocity_growth < limits["transverse_velocity"]


def analyze() -> bool:
    return PASSED


## @endcond
