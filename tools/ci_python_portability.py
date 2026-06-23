#!/usr/bin/env python3
"""Portable CI checks for the Python tooling surface."""

from __future__ import annotations

import compileall
import importlib
import os
import shutil
import sys
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[1]
REGRESSION_ROOT = REPO_ROOT / "tests" / "regression"
PYCACHE_ROOT = REPO_ROOT / "artifacts" / "pycache"
CACHE_ROOT = REPO_ROOT / "artifacts" / ".cache"
MATPLOTLIB_ROOT = REPO_ROOT / "artifacts" / "matplotlib"


def compile_tree(path: Path) -> None:
    if not compileall.compile_dir(path, quiet=1):
        raise RuntimeError(f"failed to byte-compile {path}")


def import_regression_modules() -> int:
    sys.path.insert(0, str(REGRESSION_ROOT))
    run_tests = importlib.import_module("run_tests")
    discovered = run_tests.discover_tests()
    for module_name in sorted(discovered.values()):
        importlib.import_module(module_name)
    return len(discovered)


def main() -> int:
    PYCACHE_ROOT.mkdir(parents=True, exist_ok=True)
    CACHE_ROOT.mkdir(parents=True, exist_ok=True)
    MATPLOTLIB_ROOT.mkdir(parents=True, exist_ok=True)
    sys.pycache_prefix = str(PYCACHE_ROOT)
    os.environ.setdefault("XDG_CACHE_HOME", str(CACHE_ROOT))
    os.environ.setdefault("MPLCONFIGDIR", str(MATPLOTLIB_ROOT))
    os.environ.setdefault("MPLBACKEND", "Agg")
    try:
        compile_tree(REPO_ROOT / "tests")
        compile_tree(REPO_ROOT / "tools")
        imported = import_regression_modules()
        print(f"portable Python checks passed; imported {imported} regression modules")
        return 0
    finally:
        shutil.rmtree(PYCACHE_ROOT, ignore_errors=True)
        shutil.rmtree(CACHE_ROOT, ignore_errors=True)
        shutil.rmtree(MATPLOTLIB_ROOT, ignore_errors=True)


if __name__ == "__main__":
    raise SystemExit(main())
