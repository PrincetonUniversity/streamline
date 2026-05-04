from __future__ import annotations

import math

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
NX1 = 256


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()


def _sound_speed(density: float, pressure: float) -> float:
    return math.sqrt(GAMMA * pressure / density)


def _pressure_function(pressure: float, density: float, initial_pressure: float) -> tuple[float, float]:
    if pressure > initial_pressure:
        a = 2.0 / ((GAMMA + 1.0) * density)
        b = (GAMMA - 1.0) * initial_pressure / (GAMMA + 1.0)
        root = math.sqrt(a / (pressure + b))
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


def _sample_exact_sod(x: float, pressure_star: float, velocity_star: float) -> tuple[float, float, float]:
    xi = (x - 0.5) / FINAL_TIME
    left_sound = _sound_speed(LEFT_DENSITY, LEFT_PRESSURE)
    right_sound = _sound_speed(RIGHT_DENSITY, RIGHT_PRESSURE)

    if xi <= velocity_star:
        if pressure_star > LEFT_PRESSURE:
            raise ValueError("unexpected left shock for Sod setup")

        head_speed = LEFT_VELOCITY - left_sound
        star_sound = left_sound * (pressure_star / LEFT_PRESSURE) ** ((GAMMA - 1.0) / (2.0 * GAMMA))
        tail_speed = velocity_star - star_sound
        if xi <= head_speed:
            return LEFT_DENSITY, LEFT_VELOCITY, LEFT_PRESSURE
        if xi > tail_speed:
            density = LEFT_DENSITY * (pressure_star / LEFT_PRESSURE) ** (1.0 / GAMMA)
            return density, velocity_star, pressure_star

        factor = 2.0 / (GAMMA + 1.0)
        velocity = factor * (left_sound + 0.5 * (GAMMA - 1.0) * LEFT_VELOCITY + xi)
        sound = factor * (left_sound + 0.5 * (GAMMA - 1.0) * (LEFT_VELOCITY - xi))
        density = LEFT_DENSITY * (sound / left_sound) ** (2.0 / (GAMMA - 1.0))
        pressure = LEFT_PRESSURE * (sound / left_sound) ** (2.0 * GAMMA / (GAMMA - 1.0))
        return density, velocity, pressure

    shock_speed = RIGHT_VELOCITY + right_sound * math.sqrt(
        0.5 * ((GAMMA + 1.0) * pressure_star / (GAMMA * RIGHT_PRESSURE)) +
        0.5 * (GAMMA - 1.0) / GAMMA
    )
    if xi >= shock_speed:
        return RIGHT_DENSITY, RIGHT_VELOCITY, RIGHT_PRESSURE

    density = RIGHT_DENSITY * (
        (pressure_star / RIGHT_PRESSURE + (GAMMA - 1.0) / (GAMMA + 1.0))
        / (((GAMMA - 1.0) / (GAMMA + 1.0)) * pressure_star / RIGHT_PRESSURE + 1.0)
    )
    return density, velocity_star, pressure_star


def _l1_error(values: list[float], reference: list[float]) -> float:
    return sum(abs(value - exact) for value, exact in zip(values, reference)) / len(values)


def run() -> None:
    global PASSED
    streamline.apply_input_preset("sod")
    streamline.set_setting("STREAM_DIM", "1")
    streamline.set_setting("SIM_NX1", str(NX1))
    streamline.set_setting("SIM_NX2", "1")
    streamline.set_setting("SIM_NX3", "1")
    streamline.set_setting("BLOCK_NX1", str(NX1))
    streamline.set_setting("BLOCK_NX2", "1")
    streamline.set_setting("BLOCK_NX3", "1")
    streamline.set_setting("FLUX_SOLVER", "hllc")
    streamline.build()

    output_prefix = streamline.output_prefix("sod_exact")
    output = streamline.run_binary(
        "--final-time",
        str(FINAL_TIME),
        "--output-interval",
        "1",
        "--output-prefix",
        str(output_prefix),
    )
    if "completed step=" not in output:
        PASSED = False
        return

    final_index = streamline.latest_output_index(output_prefix)
    density, velocity, pressure = streamline.active_line_density_velocity_pressure(output_prefix, final_index)

    pressure_star, velocity_star = _star_state()
    coordinates = [(index + 0.5) / NX1 for index in range(NX1)]
    exact_density: list[float] = []
    exact_velocity: list[float] = []
    exact_pressure: list[float] = []
    for x in coordinates:
        rho, vel, pre = _sample_exact_sod(x, pressure_star, velocity_star)
        exact_density.append(rho)
        exact_velocity.append(vel)
        exact_pressure.append(pre)

    density_error = _l1_error(density, exact_density)
    velocity_error = _l1_error(velocity, exact_velocity)
    pressure_error = _l1_error(pressure, exact_pressure)
    PASSED = density_error < 0.03 and velocity_error < 0.04 and pressure_error < 0.035


def analyze() -> bool:
    return PASSED
