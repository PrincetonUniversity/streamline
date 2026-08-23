"""Compile-only coverage for streamline's optional GPU build mode."""

## @file
## Compile-only coverage for streamline's optional GPU build mode.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()
    streamline.apply_input_preset("uniform")
    streamline.set_setting("STREAM_GPU", "1")
    try:
        streamline.build()
    except Exception as error:
        LOG.error("STREAM_GPU=1 compile failed: %s", error)


def run() -> None:
    global PASSED
    if not streamline.EXECUTABLE.exists():
        return
    PASSED = True
    LOG.info("STREAM_GPU=1 compile passed; execution remains hardware/CI dependent")


def analyze() -> bool:
    return PASSED

## @endcond
