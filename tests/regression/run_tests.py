#!/usr/bin/env python3

from __future__ import annotations

import argparse
import importlib
import sys
import traceback
from pathlib import Path

from scripts.utils import streamline


TEST_ROOT = Path(__file__).resolve().parent / "scripts" / "tests"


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


def run_test(test_id: str, module_name: str) -> bool:
    module = importlib.import_module(module_name)
    print(f"running {test_id}")
    if not hasattr(module, "prepare") or not hasattr(module, "run") or not hasattr(module, "analyze"):
        raise AttributeError(f"{module_name} must define prepare(), run(), and analyze()")

    module.prepare()
    module.run()
    passed = bool(module.analyze())
    print(f"{'passed' if passed else 'failed'} {test_id}")
    return passed


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Run streamline regression tests.")
    parser.add_argument("tests", nargs="*", help="Optional suite names or suite/test names.")
    args = parser.parse_args(argv)

    available = discover_tests()
    selected = select_tests(available, args.tests)
    original_settings = streamline.read_settings_text()

    failures: list[str] = []
    try:
        for test_id, module_name in selected:
            streamline.restore_settings_text(original_settings)
            streamline.reset_runtime_dirs()
            try:
                if not run_test(test_id, module_name):
                    failures.append(test_id)
            except Exception:
                failures.append(test_id)
                traceback.print_exc()
        streamline.restore_settings_text(original_settings)
        return 1 if failures else 0
    finally:
        streamline.restore_settings_text(original_settings)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
