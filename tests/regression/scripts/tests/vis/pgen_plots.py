## @file
## Visualization regression definition for problem-generator plotting outputs.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import os
from dataclasses import dataclass
from pathlib import Path
from typing import Any

os.environ.setdefault("MPLBACKEND", "Agg")

import matplotlib.pyplot as plt
import numpy as np

from scripts import coverage_manifest
from scripts.utils import regression_logging
from scripts.utils import streamline
from tools.stream_vis import plot_output
from tools.stream_vis import style_axis
from tools.stream_vis import stitch_output


@dataclass(frozen=True)
class PlotCase:
    preset: str
    variable: str
    plot_kwargs: dict[str, Any] | None
    subplot_kwargs: dict[str, Any] | None


PLOT_OPTIONS = {
    "sod": ({"mean_over_axes": 0}, None),
    "double_mach": (None, {"aspect": "equal"}),
    "blast": (None, {"aspect": "equal"}),
}
CASES = tuple(
    PlotCase(
        preset,
        "density",
        *PLOT_OPTIONS.get(preset, (None, None)),
    )
    for preset in coverage_manifest.visual_presets()
)
SEDOV_PLOT_NAME = "sedov_density_radius"
SEDOV_SHOW_RAW_SCATTER = False
MINIMUM_DENSITY_SPAN = {"blast": 1.0}

RESULTS: list[tuple[str, Path, bool]] = []
EXPENSIVE = True
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    RESULTS.clear()
    streamline.clean_runtime_dirs()
    for case in CASES:
        image_path = streamline.vis_artifact_path(case.preset)
        if image_path.exists():
            image_path.unlink()
    sedov_image = streamline.vis_artifact_path(SEDOV_PLOT_NAME)
    if sedov_image.exists():
        sedov_image.unlink()
    for case in CASES:
        streamline.apply_input_preset(case.preset)
        streamline.build()
        streamline.save_built_executable(_variant_name(case.preset))
    for preset in ("sedov_octant", "sedov_full"):
        streamline.apply_input_preset(preset)
        streamline.build()
        streamline.save_built_executable(_variant_name(preset))


def _variant_name(preset: str) -> str:
    return f"vis_{preset}"


def _sedov_density_profile(xi: np.ndarray, gamma: float = 5.0 / 3.0) -> np.ndarray:
    """Integrate the dimensionless Sedov-Taylor density similarity profile."""
    # At the strong shock, u / Rdot = 2/(gamma+1) and rho/rho0 = (gamma+1)/(gamma-1).
    grid = np.linspace(1.0, 0.01, 4000)
    velocity = np.empty_like(grid)
    density = np.empty_like(grid)
    pressure = np.empty_like(grid)
    velocity[0] = 2.0 / (gamma + 1.0)
    density[0] = (gamma + 1.0) / (gamma - 1.0)
    pressure[0] = 2.0 / (gamma + 1.0)

    def derivatives(x: float, state: np.ndarray) -> np.ndarray:
        v, d, p = state
        gap = v - x
        density_over_pressure = d / p
        velocity_derivative = (
            3.0 - (2.0 * gamma * v / x) - (1.5 * gap * v * density_over_pressure)
        ) / (gamma - (gap * gap) * density_over_pressure)
        density_derivative = -d * (velocity_derivative + (2.0 * v / x)) / gap
        pressure_derivative = d * (1.5 * v - gap * velocity_derivative)
        return np.array([velocity_derivative, density_derivative, pressure_derivative])

    for index in range(grid.size - 1):
        x = grid[index]
        step = grid[index + 1] - x
        state = np.array([velocity[index], density[index], pressure[index]])
        k1 = derivatives(x, state)
        k2 = derivatives(x + 0.5 * step, state + 0.5 * step * k1)
        k3 = derivatives(x + 0.5 * step, state + 0.5 * step * k2)
        k4 = derivatives(x + step, state + step * k3)
        next_state = state + (step / 6.0) * (k1 + (2.0 * k2) + (2.0 * k3) + k4)
        velocity[index + 1], density[index + 1], pressure[index + 1] = next_state

    # The integration runs from the shock inward; reverse for interpolation in xi.
    return np.interp(xi, grid[::-1], density[::-1])


def _sedov_radius_density(conserved: np.ndarray, lower: tuple[float, float, float],
                          upper: tuple[float, float, float]) -> tuple[np.ndarray, np.ndarray]:
    density = conserved[0]
    shape = density.shape
    axes = [
        np.linspace(lo + 0.5 * (hi - lo) / count, hi - 0.5 * (hi - lo) / count, count)
        for lo, hi, count in zip(lower, upper, (shape[2], shape[1], shape[0]))
    ]
    radius = np.sqrt(
        axes[2][:, None, None] ** 2
        + axes[1][None, :, None] ** 2
        + axes[0][None, None, :] ** 2
    )
    return radius.reshape(-1), density.reshape(-1)


SedovOutput = tuple[np.ndarray, tuple[float, float, float], tuple[float, float, float]]
SedovRun = tuple[Path, int, tuple[int, int, int]]


def _run_sedov_density_radius() -> dict[str, SedovRun] | None:
    runs: dict[str, SedovRun] = {}
    for preset, label in (("sedov_octant", "octant"), ("sedov_full", "full domain")):
        streamline.apply_input_preset(preset)
        output_prefix = streamline.output_prefix(f"vis_{preset}")
        # Capture this before applying the next preset, which mutates the
        # shared settings file.
        block_shape = (
            int(streamline.setting_value("BLOCK_NX1")),
            int(streamline.setting_value("BLOCK_NX2")),
            int(streamline.setting_value("BLOCK_NX3")),
        )
        output = streamline.run_binary(
            "--final-time", "0.08", "--output-interval", "0",
            "--output-prefix", str(output_prefix),
            executable=streamline.variant_executable(_variant_name(preset)),
        )
        if "completed step=" not in output:
            LOG.error("Sedov visual run did not report completion for preset=%s", preset)
            return None
        final_index = streamline.latest_output_index(output_prefix)
        runs[label] = (output_prefix, final_index, block_shape)
    return runs


def _parse_sedov_output(runs: dict[str, SedovRun]) -> dict[str, SedovOutput]:
    outputs: dict[str, SedovOutput] = {}
    for label, (output_prefix, final_index, block_shape) in runs.items():
        with stitch_output(output_prefix, final_index, block_shape=block_shape) as stitched:
            outputs[label] = (np.asarray(stitched.data).copy(), stitched.lower, stitched.upper)
    return outputs


def _sedov_binned_profile(
    radius: np.ndarray,
    density: np.ndarray,
    bin_edges: np.ndarray,
) -> tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """Return bin centers and the median, 10th, and 90th density percentiles."""
    bin_index = np.digitize(radius, bin_edges) - 1
    bin_count = bin_edges.size - 1
    centers = 0.5 * (bin_edges[:-1] + bin_edges[1:])
    median = np.full(bin_count, np.nan)
    lower = np.full(bin_count, np.nan)
    upper = np.full(bin_count, np.nan)

    valid = (
        np.isfinite(radius)
        & np.isfinite(density)
        & (bin_index >= 0)
        & (bin_index < bin_count)
    )
    for index in range(bin_count):
        values = density[valid & (bin_index == index)]
        if values.size:
            lower[index], median[index], upper[index] = np.percentile(
                values, (10.0, 50.0, 90.0)
            )
    return centers, median, lower, upper


def _render_sedov_density_radius(outputs: dict[str, SedovOutput]) -> tuple[Path, bool]:
    colors = {
        "octant": "#0072B2",
        "full domain": "#D55E00",
    }
    line_styles = {
        "octant": "-",
        "full domain": "--",
    }
    hatches = {
        "octant": r"\\",
        "full domain": "///",
    }
    profiles: dict[str, tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]] = {}
    radii: dict[str, np.ndarray] = {}
    densities: dict[str, np.ndarray] = {}
    for label in ("full domain", "octant"):
        conserved, lower, upper = outputs[label]
        radii[label], densities[label] = _sedov_radius_density(conserved, lower, upper)

    shock_radius = 1.152 * (0.08**0.4)
    max_radius = max(np.nanmax(radius) for radius in radii.values())
    if max_radius > shock_radius:
        # Resolve the similarity solution more finely inside the blast and
        # make the analytic shock location an exact bin boundary.
        bin_edges = np.concatenate(
            (
                np.linspace(0.0, shock_radius, 65),
                np.linspace(shock_radius, max_radius, 17)[1:],
            )
        )
    else:
        bin_edges = np.linspace(0.0, max_radius, 81)
    for label in ("full domain", "octant"):
        profiles[label] = _sedov_binned_profile(
            radii[label], densities[label], bin_edges
        )

    fig, (axis, residual_axis) = plt.subplots(
        2,
        1,
        figsize=(8.0, 7.5),
        sharex=True,
        constrained_layout=True,
        gridspec_kw={"height_ratios": (3.0, 1.0), "hspace": 0.08},
    )
    legend_handles = []
    legend_labels = []
    # Plot the full-domain reference first, then the octant comparison.
    for label in ("full domain", "octant"):
        centers, median, profile_lower, profile_upper = profiles[label]
        color = colors[label]
        if SEDOV_SHOW_RAW_SCATTER:
            axis.scatter(
                radii[label],
                densities[label],
                s=8.0,
                color=color,
                alpha=0.12,
                linewidths=0,
                rasterized=True,
                zorder=1,
            )
        valid = np.isfinite(median)
        axis.fill_between(
            centers,
            profile_lower,
            profile_upper,
            where=np.isfinite(profile_lower) & np.isfinite(profile_upper),
            color=color,
            alpha=0.20,
            hatch=hatches[label],
            edgecolor=color,
            linewidth=0,
            zorder=2,
        )
        line = axis.plot(
            centers[valid],
            median[valid],
            color=color,
            linestyle=line_styles[label],
            linewidth=2.0,
            label=label,
            # Keep the full-domain dashes visible where the profiles coincide
            # with the octant profile plotted immediately afterward.
            zorder=4 if label == "full domain" else 3,
        )[0]
        legend_handles.append(line)
        legend_labels.append(label)

    profile_xi = np.linspace(0.01, 1.0, 400)
    profile_density = _sedov_density_profile(profile_xi)
    reference = axis.plot(
        shock_radius * profile_xi,
        profile_density,
        color="black",
        linewidth=2.2,
        label="Sedov-Taylor",
        zorder=4,
    )[0]
    legend_handles.append(reference)
    legend_labels.append("Sedov-Taylor")
    axis.axvline(shock_radius, color="black", linestyle="--", linewidth=0.8, alpha=0.6)
    axis.set_ylabel("Density")
    axis.set_title("3D Sedov blast: density versus radius")
    axis.set_xlim(left=0.0)
    axis.set_ylim(bottom=0.0)
    style_axis(axis)
    axis.legend(legend_handles, legend_labels, frameon=False)

    centers = profiles["full domain"][0]
    similarity_coordinate = centers / shock_radius
    reference_density = np.where(
        similarity_coordinate <= 1.0,
        _sedov_density_profile(np.clip(similarity_coordinate, 0.01, 1.0)),
        1.0,
    )
    residual_axis.axhline(0.0, color="black", linewidth=0.8, alpha=0.7)
    residual_axis.axvline(
        shock_radius,
        color="black",
        linestyle="--",
        linewidth=0.8,
        alpha=0.6,
    )
    for label in ("full domain", "octant"):
        profile_centers, median, _, _ = profiles[label]
        valid = np.isfinite(median) & np.isfinite(reference_density)
        residual = np.full_like(median, np.nan)
        # The upstream density is one, so this is also a dimensionless
        # density residual without the singular behavior of relative error
        # where the similarity solution tends to zero at the origin.
        residual[valid] = median[valid] - reference_density[valid]
        residual_axis.plot(
            profile_centers[valid],
            residual[valid],
            color=colors[label],
            linestyle=line_styles[label],
            linewidth=1.8,
            label=label,
            zorder=4 if label == "full domain" else 3,
        )
    residual_axis.set_xlabel("Radius")
    residual_axis.set_ylabel("Density residual to Sedov-Taylor")
    residual_axis.set_xlim(left=0.0)
    style_axis(residual_axis)
    residual_axis.legend(frameon=False)
    image_path = streamline.vis_artifact_path(SEDOV_PLOT_NAME)
    fig.savefig(image_path, bbox_inches="tight", dpi=200)
    plt.close(fig)
    return image_path, image_path.exists() and image_path.stat().st_size > 0


def _render_case(case: PlotCase) -> tuple[Path, bool]:
    streamline.apply_input_preset(case.preset)
    output_prefix = streamline.output_prefix(f"vis_{case.preset}")
    output = streamline.run_binary(
        "--output-prefix", str(output_prefix),
        executable=streamline.variant_executable(_variant_name(case.preset)),
    )
    if "completed step=" not in output:
        LOG.error("visual run did not report completion for preset=%s", case.preset)
        return streamline.vis_artifact_path(case.preset), False

    final_index = streamline.latest_output_index(output_prefix)
    image_path = streamline.vis_artifact_path(case.preset)
    block_shape = (
        int(streamline.setting_value("BLOCK_NX1")),
        int(streamline.setting_value("BLOCK_NX2")),
        int(streamline.setting_value("BLOCK_NX3")),
    )
    opt = dict(var=case.variable, plot_kwargs=case.plot_kwargs, subplot_kwargs=case.subplot_kwargs)
    field_passed = True
    with stitch_output(output_prefix, final_index, block_shape=block_shape) as stitched:
        density = np.asarray(stitched.data[0])
        density_span = float(np.ptp(density)) if density.size else 0.0
        expected_problem = coverage_manifest.expected_problem_name(case.preset)
        if stitched.problem != expected_problem:
            LOG.error(
                "visual output problem mismatch preset=%s problem=%s expected=%s",
                case.preset,
                stitched.problem,
                expected_problem,
            )
            field_passed = False
        if density.size == 0 or not np.all(np.isfinite(density)):
            LOG.error("visual output density is empty or non-finite preset=%s", case.preset)
            field_passed = False
        minimum_span = MINIMUM_DENSITY_SPAN.get(case.preset)
        if minimum_span is not None and density_span < minimum_span:
            LOG.error(
                "visual output lacks expected density structure preset=%s span=%.6e minimum=%.6e",
                case.preset,
                density_span,
                minimum_span,
            )
            field_passed = False
        fig, _ = plot_output(stitched, **opt)
        fig.savefig(image_path, bbox_inches="tight", dpi=200)
        plt.close(fig)

    if not image_path.exists() or image_path.stat().st_size == 0:
        LOG.error("visual artifact missing or empty for preset=%s", case.preset)
        return image_path, False

    LOG.info(
        "wrote visual artifact preset=%s variable=%s path=%s",
        case.preset,
        case.variable,
        image_path,
    )
    return image_path, field_passed


def run() -> None:
    for case in CASES:
        image_path, passed = _render_case(case)
        RESULTS.append((case.preset, image_path, passed))
    runs = _run_sedov_density_radius()
    if runs is None:
        image_path, passed = streamline.vis_artifact_path(SEDOV_PLOT_NAME), False
    else:
        outputs = _parse_sedov_output(runs)
        image_path, passed = _render_sedov_density_radius(outputs)
    RESULTS.append((SEDOV_PLOT_NAME, image_path, passed))


def analyze() -> bool:
    return all(passed for _, _, passed in RESULTS)
## @endcond
