"""Regression audit for problem-generator registration completeness."""

## @file
## Regression audit for problem-generator registration completeness.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

from scripts import coverage_manifest
from scripts.utils import regression_logging
from scripts.utils import streamline


RESULTS: list[str] = []
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    RESULTS.clear()


def run() -> None:
    RESULTS.extend(coverage_manifest.audit(streamline.REPO_ROOT))
    if RESULTS:
        for error in RESULTS:
            LOG.error("coverage manifest audit: %s", error)
    else:
        LOG.info(
            "coverage manifest audit passed: %d sources, %d presets, %d visual presets",
            len(coverage_manifest.PROBLEM_COVERAGE),
            len(coverage_manifest.preset_inventory()),
            len(coverage_manifest.visual_presets()),
        )


def analyze() -> bool:
    return not RESULTS

## @endcond
