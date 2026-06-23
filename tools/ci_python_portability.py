#!/usr/bin/env python3
## @file
## Verify that the Python tooling surface imports and byte-compiles across supported CI platforms.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import compileall
import importlib
import os
import shutil
import sys
from pathlib import Path


## Repository root used to locate project scripts and test helpers.
REPO_ROOT = Path(__file__).resolve().parents[1]
## Regression test package root added to `sys.path` for import checks.
REGRESSION_ROOT = REPO_ROOT / "tests" / "regression"
## Temporary bytecode cache root redirected into the workspace for CI checks.
PYCACHE_ROOT = REPO_ROOT / "artifacts" / "pycache"
## Temporary XDG cache root used by imported Python dependencies during CI checks.
CACHE_ROOT = REPO_ROOT / "artifacts" / ".cache"
## Temporary Matplotlib configuration/cache root used during import checks.
MATPLOTLIB_ROOT = REPO_ROOT / "artifacts" / "matplotlib"


## Byte-compile every Python file under a tree and fail if any file cannot compile.
#  @param path Root directory to compile recursively.
#  @return `None`.
def compile_tree(path: Path) -> None:
    if not compileall.compile_dir(path, quiet=1):
        raise RuntimeError(f"failed to byte-compile {path}")


## Import the regression runner and every discovered regression test module.
#  @return Number of regression modules imported successfully.
def import_regression_modules() -> int:
    sys.path.insert(0, str(REGRESSION_ROOT))
    run_tests = importlib.import_module("run_tests")
    discovered = run_tests.discover_tests()
    for module_name in sorted(discovered.values()):
        importlib.import_module(module_name)
    return len(discovered)


## Run the portability verification and clean temporary caches on exit.
#  @return Process-style status code.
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
## @endcond
