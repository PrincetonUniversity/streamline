## @file
## Linear-wave convergence regression test definition and analysis helpers.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import numpy as np

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False
FINAL_TIME = 0.1
AMPLITUDE = 1.0e-4
GAMMA = 5.0 / 3.0
SOUND_SPEED = np.sqrt(GAMMA)
MIN_CONVERGENCE_RATIO = 1.8
FINE_ERROR_LIMITS = {
    "hllc": (2.0e-5, 2.0e-5, 2.5e-5),
    "llf": (2.0e-5, 2.0e-5, 2.5e-5),
}
DIRECTIONAL_ERROR_TOLERANCE = 1.0e-8
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()
    cases = {
        (nx1, solver, axis)
        for solver in ("hllc", "llf")
        for nx1 in (64, 128)
        for axis in ("x1",)
    }
    cases.update((64, "hllc", axis) for axis in ("x2", "x3"))
    for nx1, solver, axis in sorted(cases):
        _configure(nx1, solver, axis)
        streamline.build()
        streamline.save_built_executable(_variant_name(nx1, solver, axis))


def _configure(nx1: int, solver: str, axis: str = "x1") -> None:
    streamline.apply_input_preset("linear_wave")
    direction = {"x1": 0, "x2": 1, "x3": 2}[axis]
    streamline.set_setting("PROBLEM_AXIS", axis)
    streamline.set_setting("STREAM_DIM", str(direction + 1))
    for index in range(3):
        value = nx1 if index == direction else 4
        block_value = nx1 // 2 if index == direction else 4
        streamline.set_setting(f"SIM_NX{index + 1}", str(value))
        streamline.set_setting(f"BLOCK_NX{index + 1}", str(block_value))
    streamline.set_setting("FLUX_SOLVER", solver)


def _variant_name(nx1: int, solver: str, axis: str) -> str:
    return f"linear_wave_{solver}_{nx1}_{axis}"


def _exact_solution(x: np.ndarray) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    phase = 2.0 * np.pi * (x - SOUND_SPEED * FINAL_TIME)
    perturbation = AMPLITUDE * np.sin(phase)
    density = 1.0 + perturbation
    velocity = SOUND_SPEED * perturbation
    pressure = 1.0 + GAMMA * perturbation
    return density, velocity, pressure


def _run_case(nx1: int, solver: str, axis: str = "x1") -> tuple[float, float, float]:
    _configure(nx1, solver, axis)
    output_prefix = streamline.output_prefix(f"linear_wave_{nx1}")
    streamline.run_binary(
        "--final-time",
        str(FINAL_TIME),
        "--x1-boundary",
        "periodic",
        "--x2-boundary",
        "periodic",
        "--x3-boundary",
        "periodic",
        "--output-prefix",
        str(output_prefix),
        executable=streamline.variant_executable(_variant_name(nx1, solver, axis)),
    )
    final_index = streamline.latest_output_index(output_prefix)
    axis_index = {"x1": 0, "x2": 1, "x3": 2}[axis]
    density, velocity, pressure = streamline.active_line_density_velocity_pressure(
        output_prefix, final_index, axis=axis_index
    )
    physical = bool(
        np.all(np.isfinite(density))
        and np.all(np.isfinite(velocity))
        and np.all(np.isfinite(pressure))
        and np.all(density > 0.0)
        and np.all(pressure > 0.0)
    )
    if not physical:
        LOG.error(
            "linear wave solver=%s nx1=%d axis=%s produced non-finite or non-positive primitive states",
            solver, nx1, axis,
        )
        return (float("inf"),) * 3
    x = (np.arange(nx1, dtype=float) + 0.5) / nx1
    exact_density, exact_velocity, exact_pressure = _exact_solution(x)
    density_error = float(np.mean(np.abs(density - exact_density)))
    velocity_error = float(np.mean(np.abs(velocity - exact_velocity)))
    pressure_error = float(np.mean(np.abs(pressure - exact_pressure)))
    return density_error, velocity_error, pressure_error


def run() -> None:
    global PASSED
    PASSED = True
    for solver in ("hllc", "llf"):
        coarse = _run_case(64, solver)
        fine = _run_case(128, solver)
        ratios = tuple(coarse[index] / fine[index] for index in range(3))
        LOG.info(
            "linear wave solver=%s coarse=(rho=%0.3e, vx=%0.3e, p=%0.3e) "
            "fine=(rho=%0.3e, vx=%0.3e, p=%0.3e) ratios=(%0.2f, %0.2f, %0.2f)",
            solver, coarse[0], coarse[1], coarse[2], fine[0], fine[1], fine[2],
            ratios[0], ratios[1], ratios[2],
        )
        PASSED = PASSED and all(ratio > MIN_CONVERGENCE_RATIO for ratio in ratios)
        PASSED = PASSED and all(
            error < limit for error, limit in zip(fine, FINE_ERROR_LIMITS[solver])
        )

    reference = _run_case(64, "hllc", "x1")
    for axis in ("x2", "x3"):
        values = _run_case(64, "hllc", axis)
        differences = tuple(abs(values[index] - reference[index]) for index in range(3))
        LOG.info("linear wave directional axis=%s errors=%s differences=%s", axis, values, differences)
        PASSED = PASSED and all(
            difference < DIRECTIONAL_ERROR_TOLERANCE for difference in differences
        )


def analyze() -> bool:
    return PASSED
## @endcond
