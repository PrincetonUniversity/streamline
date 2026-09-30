"""Capture compiler and host details alongside a performance benchmark."""

## @file
## Capture compiler and host details alongside a performance benchmark.

from __future__ import annotations

import json
import os
import platform
import shutil
import subprocess
from pathlib import Path


## Run a command when available and return its successful output.
#  @param command Executable and arguments to run.
#  @return Trimmed standard output, or an empty string on failure.
def command_output(command: list[str]) -> str:
    """Return a command's output, or an empty string when it is unavailable."""
    executable = shutil.which(command[0])
    if executable is None:
        return ""
    result = subprocess.run(
        [executable, *command[1:]],
        check=False,
        capture_output=True,
        text=True,
    )
    if result.returncode != 0:
        return ""
    return (result.stdout or result.stderr).strip()


## Collect detailed CPU information from the current platform.
#  @return CPU information from `lscpu`, `sysctl`, or Python's platform data.
def cpu_info() -> str:
    """Return detailed CPU information available on the current runner."""
    lscpu = command_output(["lscpu"])
    if lscpu:
        return lscpu
    sysctl = command_output(
        ["sysctl", "-n", "machdep.cpu.brand_string", "hw.physicalcpu", "hw.logicalcpu"]
    )
    if sysctl:
        return sysctl
    return platform.processor()


## Write host and compiler information to the requested JSON path.
#  @return Zero after metadata has been written.
def main() -> int:
    """Write host and compiler information to the requested JSON path."""
    output_path = Path(os.environ.get("HOST_INFO_PATH", "artifacts/performance/metadata.json"))
    compiler = os.environ.get("COMPILER_CHOICE", "unknown")
    compiler_command = os.environ.get("OMPI_CXX", compiler)
    info = {
        "compiler": compiler,
        "compiler_command": compiler_command,
        "compiler_version": command_output([compiler_command, "--version"]),
        "architecture": platform.machine(),
        "platform": platform.platform(),
        "cpu_info": cpu_info(),
    }
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(json.dumps(info, sort_keys=True) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
