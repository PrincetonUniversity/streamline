"""Woodward-Colella interacting-blast reference and conservation regression."""

## @file
## Woodward-Colella interacting-blast reference and conservation regression.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import numpy as np

from scripts.utils import regression_logging
from scripts.utils import streamline


RESOLUTIONS = (256, 512)
FINAL_TIME = 0.038
MAX_RELATIVE_MASS_DRIFT = 2.0e-11
MAX_RELATIVE_ENERGY_DRIFT = 2.0e-11
MAX_RELATIVE_REFERENCE_L1 = (0.10, 0.15, 0.08)
MAX_PEAK_POSITION_DIFFERENCE = 0.03
MIN_DENSITY_SPAN = 1.0
PASSED = False
LOG = regression_logging.get_logger(__name__)


def _configure(resolution: int) -> None:
    streamline.apply_input_preset("blast_wave")
    streamline.set_setting("SIM_NX1", str(resolution))
    streamline.set_setting("BLOCK_NX1", "128")
    streamline.set_setting("FLUX_SOLVER", "hllc")


def _variant_name(resolution: int) -> str:
    return f"blast_wave_{resolution}"


def _integral(state: np.ndarray, variable: int) -> float:
    return float(np.mean(state[variable]))


def _coarsen_by_two(state: np.ndarray) -> np.ndarray:
    return state.reshape((*state.shape[:-1], state.shape[-1] // 2, 2)).mean(axis=-1)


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
    states: dict[int, np.ndarray] = {}
    peak_positions: dict[int, float] = {}
    for resolution in RESOLUTIONS:
        _configure(resolution)
        prefix = streamline.output_prefix(f"blast_wave_{resolution}")
        streamline.run_binary(
            "--final-time",
            str(FINAL_TIME),
            "--output-interval",
            "0",
            "--x1-boundary",
            "reflecting",
            "--output-prefix",
            str(prefix),
            executable=streamline.variant_executable(_variant_name(resolution)),
        )
        final_index = streamline.latest_output_index(prefix)
        initial, _, _ = streamline.stitched_conserved(prefix, 0)
        final, _, _ = streamline.stitched_conserved(prefix, final_index)
        density, _, pressure = streamline.primitive_fields(final)
        mass_drift = abs(_integral(final, 0) - _integral(initial, 0))
        energy_initial = _integral(initial, -1)
        energy_drift = abs(_integral(final, -1) - energy_initial) / abs(energy_initial)
        density_line = density.reshape(-1)
        peak_position = (float(np.argmax(density_line)) + 0.5) / resolution
        density_span = float(np.ptp(density_line))
        states[resolution] = final
        peak_positions[resolution] = peak_position
        case_passed = bool(
            np.all(np.isfinite(final))
            and np.all(density > 0.0)
            and np.all(pressure > 0.0)
            and mass_drift <= MAX_RELATIVE_MASS_DRIFT
            and energy_drift <= MAX_RELATIVE_ENERGY_DRIFT
            and density_span >= MIN_DENSITY_SPAN
        )
        LOG.info(
            "blast_wave resolution=%d mass_drift=%0.3e energy_drift=%0.3e "
            "density_span=%0.3e peak_position=%0.5f",
            resolution,
            mass_drift,
            energy_drift,
            density_span,
            peak_position,
        )
        PASSED = PASSED and case_passed

    coarse = states[RESOLUTIONS[0]][:, 0, 0, :]
    fine_reference = _coarsen_by_two(states[RESOLUTIONS[1]][:, 0, 0, :])
    relative_reference_l1 = tuple(
        float(
            np.mean(np.abs(coarse[index] - fine_reference[index]))
            / max(np.mean(np.abs(fine_reference[index])), np.finfo(float).eps)
        )
        for index in (0, 1, -1)
    )
    peak_difference = abs(
        peak_positions[RESOLUTIONS[0]] - peak_positions[RESOLUTIONS[1]]
    )
    LOG.info(
        "blast_wave coarse-to-reference relative_L1 density=%0.3e momentum=%0.3e "
        "energy=%0.3e peak_position_difference=%0.5f",
        relative_reference_l1[0],
        relative_reference_l1[1],
        relative_reference_l1[2],
        peak_difference,
    )
    PASSED = PASSED and all(
        error <= limit
        for error, limit in zip(
            relative_reference_l1, MAX_RELATIVE_REFERENCE_L1
        )
    )
    PASSED = PASSED and peak_difference <= MAX_PEAK_POSITION_DIFFERENCE


def analyze() -> bool:
    return PASSED


## @endcond
