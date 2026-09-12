#!/usr/bin/env python3
## @file
## Regression test runner that discovers and executes the scripted test suites.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import argparse
import importlib
import logging
import sys
import time
from pathlib import Path

from scripts.utils import regression_logging
from scripts.utils import streamline


REPO_ROOT = Path(__file__).resolve().parents[2]
TEST_ROOT = Path(__file__).resolve().parent / "scripts" / "tests"

if str(REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(REPO_ROOT))


def discover_tests() -> dict[str, str]:
    tests: dict[str, str] = {}
    for path in sorted(TEST_ROOT.glob("*/*.py")):
        if path.name == "__init__.py":
            continue
        suite = path.parent.name
        name = path.stem
        test_id = f"{suite}/{name}"
        tests[test_id] = f"scripts.tests.{suite}.{name}"
    return tests


def select_tests(available: dict[str, str], selections: list[str]) -> list[tuple[str, str]]:
    if not selections:
        return sorted(available.items())

    chosen: list[tuple[str, str]] = []
    for selection in selections:
        matched = False
        if selection in available:
            chosen.append((selection, available[selection]))
            matched = True
        else:
            prefix = f"{selection}/"
            suite_matches = sorted(
                (test_id, module_name)
                for test_id, module_name in available.items()
                if test_id.startswith(prefix)
            )
            if suite_matches:
                chosen.extend(suite_matches)
                matched = True
        if not matched:
            raise KeyError(f"unknown test or suite: {selection}")

    deduped: list[tuple[str, str]] = []
    seen: set[str] = set()
    for test_id, module_name in chosen:
        if test_id not in seen:
            seen.add(test_id)
            deduped.append((test_id, module_name))
    return deduped


def run_test(
    test_id: str, module_name: str, logger: logging.Logger
) -> tuple[bool, bool]:
    module = importlib.import_module(module_name)
    expensive = bool(getattr(module, "EXPENSIVE", False))
    logger.info("running %s%s", test_id, " (expensive)" if expensive else "")
    streamline.set_logger(logger)
    if not hasattr(module, "prepare") or not hasattr(module, "run") or not hasattr(module, "analyze"):
        raise AttributeError(f"{module_name} must define prepare(), run(), and analyze()")

    started = time.perf_counter()
    try:
        module.prepare()
        module.run()
        passed = bool(module.analyze())
    finally:
        logger.info("runtime test=%s seconds=%.3f", test_id, time.perf_counter() - started)
    skipped = bool(getattr(module, "SKIPPED", False))
    if skipped:
        logger.warning("skipped %s", test_id)
    elif passed:
        logger.info("passed %s", test_id)
    else:
        logger.error("failed %s", test_id)
    return passed, skipped


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Run streamline regression tests.")
    parser.add_argument("tests", nargs="*", help="Optional suite names or suite/test names.")
    parser.add_argument(
        "--coverage",
        action="store_true",
        help="Build regression executables with compiler coverage instrumentation.",
    )
    parser.add_argument(
        "--log-level",
        default="make",
        choices=regression_logging.LEVEL_NAMES,
        type=str.lower,
        help="Set console logging threshold.",
    )
    args = parser.parse_args(argv)
    logger = regression_logging.init_logger(regression_logging.parse_level_name(args.log_level))

    available = discover_tests()
    selected = select_tests(available, args.tests)
    logger.info("discovered %d regression tests", len(available))
    logger.info("selected %d regression tests: %s", len(selected), ", ".join(test_id for test_id, _ in selected))
    original_settings = streamline.read_settings_text()
    run_settings = (
        streamline.enable_coverage_settings(original_settings)
        if args.coverage
        else original_settings
    )
    if args.coverage:
        logger.info("enabled coverage instrumentation for regression builds")
        streamline.restore_settings_text(run_settings)
    coverage_accumulator = streamline.create_coverage_accumulator() if args.coverage else None

    failures: list[str] = []
    skipped: list[str] = []
    try:
        for test_id, module_name in selected:
            if test_id.startswith("vis/") and failures:
                skipped.append(test_id)
                logger.warning(
                    "skipping %s because earlier numerical/structural tests failed",
                    test_id,
                )
                continue
            streamline.restore_settings_text(run_settings)
            streamline.reset_runtime_dirs()
            test_logger = regression_logging.get_logger(test_id.replace("/", "."))
            try:
                passed, was_skipped = run_test(test_id, module_name, test_logger)
                if was_skipped:
                    skipped.append(test_id)
                elif not passed:
                    failures.append(test_id)
            except Exception:
                failures.append(test_id)
                test_logger.exception("exception while running %s", test_id)
            if coverage_accumulator is not None:
                streamline.collect_coverage_snapshot(coverage_accumulator)
        streamline.restore_settings_text(original_settings)
        passed_count = len(selected) - len(failures) - len(skipped)
        if failures:
            logger.error(
                "regression summary: %d failed, %d passed, %d skipped",
                len(failures), passed_count, len(skipped),
            )
            logger.error("failed tests: %s", ", ".join(failures))
        else:
            logger.info(
                "regression summary: %d passed, 0 failed, %d skipped",
                passed_count,
                len(skipped),
            )
        if coverage_accumulator is not None:
            summary_path, entries = streamline.generate_coverage_report(coverage_accumulator)
            logger.info("coverage report: %s (%d files)", summary_path, len(entries))
        return 1 if failures else 0
    finally:
        streamline.set_logger(logger)
        streamline.restore_settings_text(original_settings)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
## @endcond
