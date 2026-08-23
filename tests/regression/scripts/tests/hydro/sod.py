## @file
## Sod shock-tube regression test definition and exact-solution checks.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import numpy as np

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False

LEFT_DENSITY = 1.0
LEFT_VELOCITY = 0.0
LEFT_PRESSURE = 1.0
RIGHT_DENSITY = 0.125
RIGHT_VELOCITY = 0.0
RIGHT_PRESSURE = 0.1
GAMMA = 5.0 / 3.0
FINAL_TIME = 0.2
RESOLUTIONS = (128, 256)
MIN_CONVERGENCE_RATIO = 1.05
FINE_ERROR_LIMITS = {
    "hllc": (0.04, 0.05, 0.05),
    "llf": (0.04, 0.05, 0.05),
}
DIRECTIONAL_ERROR_TOLERANCE = 5.0e-5
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()
    cases = {
        (solver, nx1, axis)
        for solver in ("hllc", "llf")
        for nx1 in RESOLUTIONS
        for axis in ("x1",)
    }
    cases.update(("hllc", RESOLUTIONS[0], axis) for axis in ("x2", "x3"))
    for solver, nx1, axis in sorted(cases):
        _configure(solver, nx1, axis)
        streamline.build()
        streamline.save_built_executable(_variant_name(solver, nx1, axis))


def _sound_speed(density: float, pressure: float) -> float:
    return float(np.sqrt(GAMMA * pressure / density))


def _pressure_function(pressure: float, density: float, initial_pressure: float) -> tuple[float, float]:
    if pressure > initial_pressure:
        a = 2.0 / ((GAMMA + 1.0) * density)
        b = (GAMMA - 1.0) * initial_pressure / (GAMMA + 1.0)
        root = float(np.sqrt(a / (pressure + b)))
        value = (pressure - initial_pressure) * root
        derivative = root * (1.0 - 0.5 * (pressure - initial_pressure) / (pressure + b))
        return value, derivative

    sound_speed = _sound_speed(density, initial_pressure)
    exponent = (GAMMA - 1.0) / (2.0 * GAMMA)
    ratio = pressure / initial_pressure
    value = 2.0 * sound_speed * (ratio**exponent - 1.0) / (GAMMA - 1.0)
    derivative = ratio ** (-(GAMMA + 1.0) / (2.0 * GAMMA)) / (density * sound_speed)
    return value, derivative


def _star_state() -> tuple[float, float]:
    pressure = 0.5 * (LEFT_PRESSURE + RIGHT_PRESSURE)
    for _ in range(64):
        left_value, left_derivative = _pressure_function(pressure, LEFT_DENSITY, LEFT_PRESSURE)
        right_value, right_derivative = _pressure_function(pressure, RIGHT_DENSITY, RIGHT_PRESSURE)
        residual = left_value + right_value + RIGHT_VELOCITY - LEFT_VELOCITY
        update = residual / (left_derivative + right_derivative)
        next_pressure = max(1.0e-12, pressure - update)
        if abs(next_pressure - pressure) < 1.0e-12:
            pressure = next_pressure
            break
        pressure = next_pressure

    left_value, _ = _pressure_function(pressure, LEFT_DENSITY, LEFT_PRESSURE)
    right_value, _ = _pressure_function(pressure, RIGHT_DENSITY, RIGHT_PRESSURE)
    velocity = 0.5 * (LEFT_VELOCITY + RIGHT_VELOCITY + right_value - left_value)
    return pressure, velocity


def _exact_sod(positions: np.ndarray, pressure_star: float, velocity_star: float) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    xi = (positions - 0.5) / FINAL_TIME
    left_sound = _sound_speed(LEFT_DENSITY, LEFT_PRESSURE)
    right_sound = _sound_speed(RIGHT_DENSITY, RIGHT_PRESSURE)
    density = np.empty_like(positions)
    velocity = np.empty_like(positions)
    pressure = np.empty_like(positions)

    if pressure_star > LEFT_PRESSURE:
        raise ValueError("unexpected left shock for Sod setup")

    head_speed = LEFT_VELOCITY - left_sound
    star_sound = left_sound * (pressure_star / LEFT_PRESSURE) ** ((GAMMA - 1.0) / (2.0 * GAMMA))
    tail_speed = velocity_star - star_sound
    shock_speed = RIGHT_VELOCITY + right_sound * float(
        np.sqrt(
            0.5 * ((GAMMA + 1.0) * pressure_star / (GAMMA * RIGHT_PRESSURE)) +
            0.5 * (GAMMA - 1.0) / GAMMA
        )
    )
    left_star_density = LEFT_DENSITY * (pressure_star / LEFT_PRESSURE) ** (1.0 / GAMMA)
    right_star_density = RIGHT_DENSITY * (
        (pressure_star / RIGHT_PRESSURE + (GAMMA - 1.0) / (GAMMA + 1.0))
        / (((GAMMA - 1.0) / (GAMMA + 1.0)) * pressure_star / RIGHT_PRESSURE + 1.0)
    )
    factor = 2.0 / (GAMMA + 1.0)

    left_mask = xi <= velocity_star
    left_data_mask = left_mask & (xi <= head_speed)
    left_star_mask = left_mask & (xi > tail_speed)
    left_fan_mask = left_mask & ~(left_data_mask | left_star_mask)

    density[left_data_mask] = LEFT_DENSITY
    velocity[left_data_mask] = LEFT_VELOCITY
    pressure[left_data_mask] = LEFT_PRESSURE

    density[left_star_mask] = left_star_density
    velocity[left_star_mask] = velocity_star
    pressure[left_star_mask] = pressure_star

    if np.any(left_fan_mask):
        xi_fan = xi[left_fan_mask]
        fan_velocity = factor * (left_sound + 0.5 * (GAMMA - 1.0) * LEFT_VELOCITY + xi_fan)
        fan_sound = factor * (left_sound + 0.5 * (GAMMA - 1.0) * (LEFT_VELOCITY - xi_fan))
        density[left_fan_mask] = LEFT_DENSITY * (fan_sound / left_sound) ** (2.0 / (GAMMA - 1.0))
        velocity[left_fan_mask] = fan_velocity
        pressure[left_fan_mask] = LEFT_PRESSURE * (fan_sound / left_sound) ** (
            2.0 * GAMMA / (GAMMA - 1.0)
        )

    right_data_mask = ~left_mask & (xi >= shock_speed)
    right_star_mask = ~left_mask & ~right_data_mask

    density[right_data_mask] = RIGHT_DENSITY
    velocity[right_data_mask] = RIGHT_VELOCITY
    pressure[right_data_mask] = RIGHT_PRESSURE

    density[right_star_mask] = right_star_density
    velocity[right_star_mask] = velocity_star
    pressure[right_star_mask] = pressure_star

    return density, velocity, pressure


def _l1_error(values: np.ndarray, reference: np.ndarray) -> float:
    return float(np.mean(np.abs(values - reference)))


def _configure(solver: str, nx1: int, axis: str) -> None:
    streamline.apply_input_preset("sod")
    direction = {"x1": 0, "x2": 1, "x3": 2}[axis]
    streamline.set_setting("PROBLEM_AXIS", axis)
    streamline.set_setting("STREAM_DIM", str(direction + 1))
    for index in range(3):
        value = nx1 if index == direction else 4
        block_value = nx1 if index == direction else 4
        streamline.set_setting(f"SIM_NX{index + 1}", str(value))
        streamline.set_setting(f"BLOCK_NX{index + 1}", str(block_value))
    streamline.set_setting("FLUX_SOLVER", solver)


def _variant_name(solver: str, nx1: int, axis: str) -> str:
    return f"sod_{solver}_{nx1}_{axis}"


def _run_case(solver: str, nx1: int, axis: str = "x1") -> tuple[float, float, float]:
    _configure(solver, nx1, axis)
    direction = {"x1": 0, "x2": 1, "x3": 2}[axis]

    output_prefix = streamline.output_prefix(f"sod_{solver}_{nx1}")
    output = streamline.run_binary(
        "--final-time", str(FINAL_TIME), "--output-interval", "1",
        "--output-prefix", str(output_prefix),
        executable=streamline.variant_executable(_variant_name(solver, nx1, axis)),
    )
    if "completed step=" not in output:
        raise RuntimeError(f"Sod solver={solver} nx1={nx1} did not complete")
    final_index = streamline.latest_output_index(output_prefix)
    density, velocity, pressure = streamline.active_line_density_velocity_pressure(
        output_prefix, final_index, axis=direction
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
            "Sod solver=%s nx1=%d axis=%s produced non-finite or non-positive primitive states",
            solver, nx1, axis,
        )
        return (float("inf"),) * 3
    coordinates = (np.arange(nx1, dtype=float) + 0.5) / nx1
    pressure_star, velocity_star = _star_state()
    exact_density, exact_velocity, exact_pressure = _exact_sod(
        coordinates, pressure_star, velocity_star
    )
    return (
        _l1_error(np.asarray(density), exact_density),
        _l1_error(np.asarray(velocity), exact_velocity),
        _l1_error(np.asarray(pressure), exact_pressure),
    )


def run() -> None:
    global PASSED
    PASSED = True
    errors: dict[str, dict[int, tuple[float, float, float]]] = {}
    for solver in ("hllc", "llf"):
        errors[solver] = {nx1: _run_case(solver, nx1) for nx1 in RESOLUTIONS}
        coarse = errors[solver][RESOLUTIONS[0]]
        fine = errors[solver][RESOLUTIONS[1]]
        ratios = tuple(coarse[index] / fine[index] for index in range(3))
        LOG.info(
            "Sod solver=%s coarse=%s fine=%s convergence=(%0.2f, %0.2f, %0.2f)",
            solver, coarse, fine, ratios[0], ratios[1], ratios[2],
        )
        PASSED = PASSED and all(np.isfinite(value) and value > 0.0 for value in fine)
        PASSED = PASSED and all(ratio > MIN_CONVERGENCE_RATIO for ratio in ratios)
        PASSED = PASSED and all(
            error < limit for error, limit in zip(fine, FINE_ERROR_LIMITS[solver])
        )

    reference = _run_case("hllc", RESOLUTIONS[0], "x1")
    for axis in ("x2", "x3"):
        values = _run_case("hllc", RESOLUTIONS[0], axis)
        differences = tuple(abs(values[index] - reference[index]) for index in range(3))
        LOG.info("Sod directional axis=%s errors=%s differences=%s", axis, values, differences)
        PASSED = PASSED and all(
            difference < DIRECTIONAL_ERROR_TOLERANCE for difference in differences
        )


def analyze() -> bool:
    return PASSED
## @endcond
