## @file
## Input-preset regression test definition and validation helpers.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

from scripts.utils import regression_logging
from scripts.utils import streamline


RESULTS: list[tuple[str, bool]] = []
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    RESULTS.clear()
    streamline.clean_runtime_dirs()


def run() -> None:
    for preset in ("sod", "kelvin_helmholtz", "blast", "uniform", "linear_wave", "blast_wave", "carbuncle"):
        streamline.apply_input_preset(preset)
        streamline.build()
        output = streamline.run_binary("--self-test")
        passed = "self-test: PASS" in output
        RESULTS.append((preset, passed))
        if passed:
            LOG.info("self-test passed for preset=%s", preset)
        else:
            LOG.error("self-test failed for preset=%s", preset)


def analyze() -> bool:
    return all(passed for _, passed in RESULTS)
## @endcond
