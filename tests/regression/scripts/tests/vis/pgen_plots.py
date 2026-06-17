## @file
## Visualization smoke-test definition for problem-generator plotting outputs.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import os
from dataclasses import dataclass
from pathlib import Path

os.environ.setdefault("MPLBACKEND", "Agg")

import matplotlib.pyplot as plt

from scripts.utils import regression_logging
from scripts.utils import streamline
from tools.stream_vis import plot_output
from tools.stream_vis import stitch_output


@dataclass(frozen=True)
class PlotCase:
    preset: str
    variable: str

CASES = (
    PlotCase("sod", "density"),
    PlotCase("blast_wave", "density"),
    PlotCase("linear_wave", "density"),
    PlotCase("double_mach", "density"),
    PlotCase("kelvin_helmholtz", "density"),
    PlotCase("uniform", "mom1"),
    PlotCase("blast", "density"),
    PlotCase("carbuncle", "density"),
)

RESULTS: list[tuple[str, Path, bool]] = []
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    RESULTS.clear()
    streamline.clean_runtime_dirs()
    for case in CASES:
        image_path = streamline.vis_artifact_path(case.preset)
        if image_path.exists():
            image_path.unlink()


def _render_case(case: PlotCase) -> tuple[Path, bool]:
    streamline.apply_input_preset(case.preset)
    streamline.build()
    output_prefix = streamline.output_prefix(f"vis_{case.preset}")
    output = streamline.run_binary("--output-prefix", str(output_prefix))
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
    with stitch_output(output_prefix, final_index, block_shape=block_shape) as stitched:
        fig, _ = plot_output(stitched, var=case.variable)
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
    return image_path, True


def run() -> None:
    for case in CASES:
        image_path, passed = _render_case(case)
        RESULTS.append((case.preset, image_path, passed))


def analyze() -> bool:
    return all(passed for _, _, passed in RESULTS)
## @endcond
