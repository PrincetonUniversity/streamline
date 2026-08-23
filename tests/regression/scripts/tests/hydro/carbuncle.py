## @file
## Carbuncle instability regression test definition and analysis helpers.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import numpy as np

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False
FINAL_TIME = 0.03
LIMITS = {
    "hllc": {"planarity": 1.0e-10, "density_spread": 1.0e-11, "transverse_velocity": 0.03},
    "llf": {"planarity": 1.0e-8, "density_spread": 1.0e-8, "transverse_velocity": 0.03},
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


def run() -> None:
    global PASSED
    PASSED = True
    for solver in ("hllc", "llf"):
        streamline.apply_input_preset("carbuncle")
        streamline.set_setting("FLUX_SOLVER", solver)
        output_prefix = streamline.output_prefix(f"carbuncle_{solver}")
        streamline.run_binary(
            "--final-time", str(FINAL_TIME), "--x1-boundary", "outflow",
            "--x2-boundary", "periodic", "--output-prefix", str(output_prefix),
            executable=streamline.variant_executable(_variant_name(solver)),
        )
        final_index = streamline.latest_output_index(output_prefix)
        conserved, _, _ = streamline.stitched_conserved(output_prefix, final_index)
        density = conserved[0, 0, :, :]
        mom1 = conserved[1, 0, :, :]
        mom2 = conserved[2, 0, :, :]
        energy = conserved[3, 0, :, :]
        velocity1 = mom1 / density
        velocity2 = mom2 / density
        pressure = (energy - 0.5 * density * (velocity1 * velocity1 + velocity2 * velocity2)) * (5.0 / 3.0 - 1.0)

        x = (np.arange(density.shape[1], dtype=float) + 0.5) / density.shape[1]
        shock_window = (x >= 0.22) & (x <= 0.34)
        shock_slice = density[:, shock_window]
        mean_by_x = np.mean(shock_slice, axis=0, keepdims=True)
        planar_shock_variation = float(np.max(np.abs(shock_slice - mean_by_x)))
        transverse_density_spread = float(np.max(np.std(shock_slice, axis=0)))
        transverse_velocity_growth = float(np.max(np.abs(velocity2[:, shock_window])))
        finite_positive = bool(np.all(np.isfinite(conserved)) and np.all(pressure > 0.0))
        LOG.info(
            "carbuncle solver=%s min_pressure=%0.3e planar_variation=%0.3e "
            "transverse_density_spread=%0.3e transverse_velocity_growth=%0.3e",
            solver, float(pressure.min()), planar_shock_variation,
            transverse_density_spread, transverse_velocity_growth,
        )
        limits = LIMITS[solver]
        PASSED = PASSED and finite_positive and planar_shock_variation < limits["planarity"]
        PASSED = PASSED and transverse_density_spread < limits["density_spread"]
        PASSED = PASSED and transverse_velocity_growth < limits["transverse_velocity"]


def analyze() -> bool:
    return PASSED
## @endcond
