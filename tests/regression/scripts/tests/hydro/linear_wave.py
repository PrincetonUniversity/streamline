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
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()


def _configure(nx1: int) -> None:
    streamline.apply_input_preset("linear_wave")
    streamline.set_setting("SIM_NX1", str(nx1))
    streamline.set_setting("BLOCK_NX1", str(nx1 // 2))
    streamline.set_setting("FLUX_SOLVER", "hllc")


def _exact_solution(x: np.ndarray) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    phase = 2.0 * np.pi * (x - SOUND_SPEED * FINAL_TIME)
    perturbation = AMPLITUDE * np.sin(phase)
    density = 1.0 + perturbation
    velocity = SOUND_SPEED * perturbation
    pressure = 1.0 + GAMMA * perturbation
    return density, velocity, pressure


def _run_case(nx1: int) -> tuple[float, float, float]:
    _configure(nx1)
    streamline.build()
    output_prefix = streamline.output_prefix(f"linear_wave_{nx1}")
    streamline.run_binary(
        "--final-time",
        str(FINAL_TIME),
        "--x1-boundary",
        "periodic",
        "--output-prefix",
        str(output_prefix),
    )
    final_index = streamline.latest_output_index(output_prefix)
    density, velocity, pressure = streamline.active_line_density_velocity_pressure(output_prefix, final_index)
    x = (np.arange(nx1, dtype=float) + 0.5) / nx1
    exact_density, exact_velocity, exact_pressure = _exact_solution(x)
    density_error = float(np.mean(np.abs(density - exact_density)))
    velocity_error = float(np.mean(np.abs(velocity - exact_velocity)))
    pressure_error = float(np.mean(np.abs(pressure - exact_pressure)))
    return density_error, velocity_error, pressure_error


def run() -> None:
    global PASSED
    coarse = _run_case(64)
    fine = _run_case(128)
    LOG.info(
        "linear wave errors: coarse=(rho=%0.3e, vx=%0.3e, p=%0.3e) fine=(rho=%0.3e, vx=%0.3e, p=%0.3e)",
        coarse[0],
        coarse[1],
        coarse[2],
        fine[0],
        fine[1],
        fine[2],
    )

    PASSED = (
        coarse[0] / fine[0] > 1.8
        and coarse[1] / fine[1] > 1.8
        and coarse[2] / fine[2] > 1.8
        and fine[0] < 2.0e-5
        and fine[1] < 2.0e-5
        and fine[2] < 2.5e-5
    )


def analyze() -> bool:
    return PASSED
## @endcond
