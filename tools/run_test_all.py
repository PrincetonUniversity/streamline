#!/usr/bin/env python3
## @file
## Run all executable test stages and summarize failures compactly.

from __future__ import annotations

import os
import re
import subprocess
import sys
from collections import deque
from dataclasses import dataclass, field
from pathlib import Path

## Repository root used as the working directory for all verification stages.
REPO_ROOT = Path(__file__).resolve().parents[1]
## Regex used to retain high-signal failure lines from command output.
HIGHLIGHT_PATTERN = re.compile(
    r"(error|failed|failure|traceback|assert|exception|make: \*\*\*)",
    re.IGNORECASE,
)


## Ordered stage definition for `tools/run_test_all.py`.
@dataclass
class Step:
    ## Human-readable stage name shown in progress and summary output.
    name: str
    ## Command vector executed for the stage.
    command: list[str]
    ## Environment variable overrides applied only while this stage runs.
    env_updates: dict[str, str | None] = field(default_factory=dict)


## Result record captured after one `Step` completes.
@dataclass
class StepResult:
    ## Stage definition that was executed.
    step: Step
    ## Process exit code returned by the stage command.
    returncode: int
    ## Deduplicated failure-oriented log lines captured during execution.
    highlights: list[str]
    ## Trailing output lines retained for fallback failure summaries.
    tail: list[str]


## Run one verification stage, stream its output, and capture a compact result record.
#  @param step Stage definition to execute.
#  @return Result object containing exit status and condensed failure context.
def run_step(step: Step) -> StepResult:
    print(f"\n==> Running {step.name}")
    print(f"    {' '.join(step.command)}")
    sys.stdout.flush()

    env = os.environ.copy()
    for key, value in step.env_updates.items():
        if value is None:
            env.pop(key, None)
        else:
            env[key] = value

    process = subprocess.Popen(
        step.command,
        cwd=REPO_ROOT,
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        bufsize=1,
    )

    tail: deque[str] = deque(maxlen=25)
    highlights: list[str] = []
    assert process.stdout is not None
    for line in process.stdout:
        sys.stdout.write(line)
        tail.append(line.rstrip())
        if HIGHLIGHT_PATTERN.search(line):
            stripped = line.rstrip()
            if stripped not in highlights:
                highlights.append(stripped)

    returncode = process.wait()
    print(f"<== {step.name}: {'PASS' if returncode == 0 else 'FAIL'} (exit {returncode})")
    sys.stdout.flush()
    return StepResult(step=step, returncode=returncode, highlights=highlights[-12:], tail=list(tail))


## Print a stage-by-stage summary and return a process-style exit code.
#  @param results Completed stage results in execution order.
#  @return Zero when every stage passed, otherwise one.
def summarize(results: list[StepResult]) -> int:
    failed = [result for result in results if result.returncode != 0]
    n_tst = max(len(result.step.name) for result in results)

    print("\n=== test-all summary ===")
    for result in results:
        if result.returncode == 0:
            status = "PASS"
            prefix = "✅"
        else:
            status = f"FAIL ({result.returncode})"
            prefix = "❌"
        print(f"{prefix} {result.step.name:<{n_tst}}: {status}")

    if not failed:
        print("All stages passed.")
        return 0

    print("\nFailed stage details:")
    for result in failed:
        print(f"\n[{result.step.name}] exit {result.returncode}")
        details = result.highlights or result.tail[-12:]
        for line in details:
            if line:
                print(f"  {line}")

    return 1


## Execute every executable test stage, continuing after failures so the
## summary can report all problems in one run.
#  @return Process exit code for the aggregated run.
def main() -> int:
    make = os.environ.get("MAKE", "make")
    clear_make_env = {"MAKEFLAGS": None, "MFLAGS": None, "MAKELEVEL": None}
    steps = [
        Step(
            name="regression",
            # Use the Makefile target so regression runs through the project's
            # configured Python environment (uv when available), just like
            # `make regression` and CI.  Calling sys.executable directly can
            # select a host interpreter without NumPy or the other project
            # dependencies.
            command=[make, "regression"],
            env_updates=clear_make_env,
        ),
        Step(name="harness-test", command=[make, "harness-test"]),
        Step(name="self-test", command=[make, "test"]),
        Step(name="pybind-test", command=[make, "pybind-test"]),
    ]

    results = [run_step(step) for step in steps]
    return summarize(results)


if __name__ == "__main__":
    raise SystemExit(main())
