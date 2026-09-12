"""Kelvin-Helmholtz perturbation-growth and conservation regression."""

## @file
## Kelvin-Helmholtz perturbation-growth and conservation regression.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import numpy as np

from scripts.utils import regression_logging
from scripts.utils import streamline


SOLVERS = ("hllc", "llf")
SAMPLE_TIMES = (0.0, 0.5, 1.0)
MIN_TRANSVERSE_ENERGY_GROWTH = 3.0
MIN_MIXED_CELL_FRACTION = 0.02
MAX_RELATIVE_CONSERVATION_DRIFT = 2.0e-10
PASSED = False
LOG = regression_logging.get_logger(__name__)


def _configure(solver: str) -> None:
    streamline.apply_input_preset("kelvin_helmholtz")
    streamline.set_setting("SIM_NX1", "64")
    streamline.set_setting("SIM_NX2", "64")
    streamline.set_setting("SIM_NX3", "1")
    streamline.set_setting("BLOCK_NX1", "32")
    streamline.set_setting("BLOCK_NX2", "32")
    streamline.set_setting("BLOCK_NX3", "1")
    streamline.set_setting("FLUX_SOLVER", solver)


def _variant_name(solver: str) -> str:
    return f"kelvin_helmholtz_{solver}"


def _diagnostics(state: np.ndarray) -> tuple[float, float, np.ndarray]:
    density, velocities, _ = streamline.primitive_fields(state)
    transverse_energy = float(np.mean(0.5 * density * velocities[1] ** 2))
    mixed_fraction = float(np.mean((density > 1.05) & (density < 1.95)))
    conserved_means = np.mean(state, axis=(1, 2, 3))
    return transverse_energy, mixed_fraction, conserved_means


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()
    for solver in SOLVERS:
        _configure(solver)
        streamline.build()
        streamline.save_built_executable(_variant_name(solver))


def run() -> None:
    global PASSED
    PASSED = True
    for solver in SOLVERS:
        _configure(solver)
        diagnostics: list[tuple[float, float, np.ndarray]] = []
        for sample_time in SAMPLE_TIMES:
            prefix = streamline.output_prefix(f"kelvin_helmholtz_{solver}_{sample_time:.1f}")
            arguments = [
                "--output-interval",
                "0",
                "--x1-boundary",
                "periodic",
                "--x2-boundary",
                "periodic",
                "--output-prefix",
                str(prefix),
            ]
            if sample_time == 0.0:
                arguments.extend(("--max-steps", "0"))
            else:
                arguments.extend(("--final-time", str(sample_time)))
            streamline.run_binary(
                *arguments,
                executable=streamline.variant_executable(_variant_name(solver)),
            )
            final_index = streamline.latest_output_index(prefix)
            state, _, _ = streamline.stitched_conserved(prefix, final_index)
            density, _, pressure = streamline.primitive_fields(state)
            sample_diagnostics = _diagnostics(state)
            diagnostics.append(sample_diagnostics)
            LOG.info(
                "kelvin_helmholtz solver=%s time=%0.2f transverse_energy=%0.6e "
                "mixed_fraction=%0.4f",
                solver,
                sample_time,
                sample_diagnostics[0],
                sample_diagnostics[1],
            )
            PASSED = PASSED and bool(
                np.all(np.isfinite(state))
                and np.all(density > 0.0)
                and np.all(pressure > 0.0)
            )

        initial_energy, _, initial_means = diagnostics[0]
        final_energy, final_mixed_fraction, final_means = diagnostics[-1]
        energy_growth = final_energy / initial_energy
        relative_conservation_drift = float(
            np.max(np.abs(final_means - initial_means) / np.maximum(np.abs(initial_means), 1.0))
        )
        LOG.info(
            "kelvin_helmholtz solver=%s transverse_energy_growth=%0.3f "
            "final_mixed_fraction=%0.4f conservation_drift=%0.3e",
            solver,
            energy_growth,
            final_mixed_fraction,
            relative_conservation_drift,
        )
        PASSED = PASSED and energy_growth >= MIN_TRANSVERSE_ENERGY_GROWTH
        PASSED = PASSED and final_mixed_fraction >= MIN_MIXED_CELL_FRACTION
        PASSED = PASSED and relative_conservation_drift <= MAX_RELATIVE_CONSERVATION_DRIFT


def analyze() -> bool:
    return PASSED


## @endcond
