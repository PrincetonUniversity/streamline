from __future__ import annotations

from scripts.utils import streamline


RESULTS: list[tuple[str, bool]] = []


def prepare() -> None:
    RESULTS.clear()
    streamline.clean_runtime_dirs()


def run() -> None:
    for preset in ("sod", "kelvin_helmholtz", "blast", "uniform", "linear_wave", "blast_wave", "carbuncle"):
        streamline.apply_input_preset(preset)
        streamline.build()
        output = streamline.run_binary("--self-test")
        RESULTS.append((preset, "self-test: PASS" in output))


def analyze() -> bool:
    return all(passed for _, passed in RESULTS)
