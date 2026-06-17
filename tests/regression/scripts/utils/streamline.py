## @file
## Shared filesystem, build, run, and HDF5 helpers for regression test scripts.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import logging
import os
import re
import shutil
import subprocess
from pathlib import Path

import numpy as np

from scripts.utils import regression_logging


REPO_ROOT = Path(__file__).resolve().parents[4]
ARTIFACTS_DIR = REPO_ROOT / "artifacts"
VIS_ARTIFACTS_DIR = ARTIFACTS_DIR / "vis"
REGRESSION_ROOT = REPO_ROOT / "tests" / "regression"
INPUTS_DIR = REPO_ROOT / "inputs"
SETTINGS_PATH = REGRESSION_ROOT / "settings.mk"
DEFAULT_SETTINGS_PATH = REPO_ROOT / "settings.mk"
BIN_DIR = REGRESSION_ROOT / "bin"
OBJ_DIR = REGRESSION_ROOT / "obj"
TMP_DIR = REGRESSION_ROOT / "tmp"
EXECUTABLE = BIN_DIR / "streamline"

try:
    import h5py  # type: ignore
except ModuleNotFoundError as exc:  # pragma: no cover - environment-dependent
    raise ModuleNotFoundError("h5py is required for regression tests") from exc


_LOGGER = regression_logging.get_logger("streamline")


def set_logger(logger: logging.Logger | None) -> None:
    global _LOGGER
    _LOGGER = logger or regression_logging.get_logger("streamline")


def get_logger() -> logging.Logger:
    return _LOGGER


def _log_output_line(logger: logging.Logger, level: int, line: str) -> None:
    if level == regression_logging.MAKE_LEVEL:
        logger.make(line)
        return
    if level == regression_logging.STREAMLINE_LEVEL:
        logger.streamline(line)
        return
    logger.log(level, line)


def read_settings_text() -> str:
    if not SETTINGS_PATH.exists():
        return DEFAULT_SETTINGS_PATH.read_text(encoding="utf-8")
    return SETTINGS_PATH.read_text(encoding="utf-8")


def restore_settings_text(contents: str) -> None:
    SETTINGS_PATH.write_text(contents, encoding="utf-8")


def restore_default_settings() -> None:
    apply_input_preset("sod")


def reset_runtime_dirs() -> None:
    BIN_DIR.mkdir(parents=True, exist_ok=True)
    OBJ_DIR.mkdir(parents=True, exist_ok=True)
    TMP_DIR.mkdir(parents=True, exist_ok=True)
    SETTINGS_PATH.parent.mkdir(parents=True, exist_ok=True)


def clean_runtime_dirs() -> None:
    for path in (BIN_DIR, OBJ_DIR, TMP_DIR):
        if path.exists():
            shutil.rmtree(path)
    reset_runtime_dirs()


def ensure_artifacts_dir(path: Path) -> Path:
    path.mkdir(parents=True, exist_ok=True)
    return path


def vis_artifact_dir() -> Path:
    return ensure_artifacts_dir(VIS_ARTIFACTS_DIR)


def vis_artifact_path(name: str) -> Path:
    return vis_artifact_dir() / f"{name}.png"


def optional_setting_value(key: str) -> str | None:
    pattern = re.compile(rf"^{re.escape(key)}\s*=\s*(.+)$", re.MULTILINE)
    match = pattern.search(read_settings_text())
    return None if match is None else match.group(1).strip()


def upsert_setting(contents: str, key: str, value: str) -> str:
    pattern = re.compile(rf"^({re.escape(key)}\s*=\s*)(.+)$", re.MULTILINE)
    updated, count = pattern.subn(rf"\g<1>{value}", contents, count=1)
    if count == 1:
        return updated

    lines = contents.splitlines()
    insertion_index = 2 if len(lines) >= 2 and lines[1] == "" else 0
    lines.insert(insertion_index, f"{key} = {value}")
    if insertion_index > 0:
        lines.insert(insertion_index + 1, "")
    return "\n".join(lines) + "\n"


def infer_default_compiler_choice() -> str:
    try:
        completed = subprocess.run(
            ["c++", "--version"],
            cwd=REPO_ROOT,
            check=True,
            capture_output=True,
            text=True,
        )
    except (FileNotFoundError, subprocess.CalledProcessError):
        return "g++"

    version_text = f"{completed.stdout}\n{completed.stderr}".lower()
    if "apple clang" in version_text:
        return "clang++-apple"
    if "intel" in version_text or "oneapi" in version_text or "icpx" in version_text:
        return "icpx"
    if "clang" in version_text:
        return "clang++"
    if "g++" in version_text or "gcc" in version_text:
        return "g++"
    return "g++"


def apply_input_preset(name: str) -> None:
    source = INPUTS_DIR / f"{name}.mk"
    compiler_choice = optional_setting_value("COMPILER_CHOICE") or infer_default_compiler_choice()
    contents = source.read_text(encoding="utf-8")
    SETTINGS_PATH.write_text(
        upsert_setting(contents, "COMPILER_CHOICE", compiler_choice),
        encoding="utf-8",
    )


def setting_value(key: str) -> str:
    value = optional_setting_value(key)
    if value is None:
        raise KeyError(f"missing setting: {key}")
    return value


def set_setting(key: str, value: str) -> None:
    pattern = re.compile(rf"^({re.escape(key)}\s*=\s*)(.+)$", re.MULTILINE)
    current = read_settings_text()
    updated, count = pattern.subn(rf"\g<1>{value}", current, count=1)
    if count != 1:
        raise KeyError(f"missing setting: {key}")
    restore_settings_text(updated)


def make_args(*extra: str) -> list[str]:
    return [
        "make",
        f"SETUP={SETTINGS_PATH}",
        f"EXE_DIR={BIN_DIR}/",
        f"OBJ_DIR={OBJ_DIR}/",
        *extra,
    ]


def run_command(
    *args: str,
    logger: logging.Logger | None = None,
    output_level: int = logging.INFO,
) -> str:
    active_logger = logger or get_logger()
    env = dict(os.environ)
    path_entries = [
        "/opt/homebrew/bin",
        "/opt/homebrew/opt/open-mpi/bin",
        "/opt/homebrew/opt/hdf5/bin",
        "/usr/local/bin",
        "/usr/local/opt/open-mpi/bin",
        "/usr/local/opt/hdf5/bin",
    ]
    existing_path = env.get("PATH", "")
    env["PATH"] = os.pathsep.join(
        [entry for entry in path_entries if os.path.isdir(entry)] + [existing_path]
    )
    env.pop("MAKEFLAGS", None)
    env.pop("MFLAGS", None)
    env.pop("MAKELEVEL", None)
    command_text = " ".join(args)
    active_logger.info("running command: %s", command_text)

    captured_lines: list[str] = []
    with subprocess.Popen(
        args,
        cwd=REPO_ROOT,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        env=env,
        text=True,
        bufsize=1,
    ) as process:
        assert process.stdout is not None
        for line in process.stdout:
            captured_lines.append(line)
            _log_output_line(active_logger, output_level, line.rstrip())
        return_code = process.wait()

    output = "".join(captured_lines)
    if return_code != 0:
        active_logger.error("command failed with exit code %s: %s", return_code, command_text)
        raise subprocess.CalledProcessError(return_code, args, output=output)
    return output


def build() -> str:
    run_command(*make_args("clean"), output_level=regression_logging.MAKE_LEVEL)
    return run_command(*make_args(), output_level=regression_logging.MAKE_LEVEL)


def run_binary(*args: str) -> str:
    command = ["env", "OMPI_MCA_btl=self", str(EXECUTABLE), *args]
    return run_command(*command, output_level=regression_logging.STREAMLINE_LEVEL)


def run_mpi_binary(ranks: int, *args: str) -> str:
    command = ["mpiexec", "--oversubscribe", "-n", str(ranks), str(EXECUTABLE), *args]
    return run_command(*command, output_level=regression_logging.STREAMLINE_LEVEL)


def output_prefix(name: str) -> Path:
    reset_runtime_dirs()
    return TMP_DIR / name


def output_path(prefix: Path, output_index: int) -> Path:
    return prefix.parent / f"{prefix.name}_out{output_index:04d}.h5"


def latest_output_index(prefix: Path) -> int:
    pattern = f"{prefix.name}_out*.h5"
    matches = sorted(prefix.parent.glob(pattern))
    if not matches:
        raise FileNotFoundError(f"no outputs matched {pattern}")
    return max(int(path.stem[-4:]) for path in matches)


def h5_attribute(prefix: Path, output_index: int, attribute: str) -> str:
    filename = output_path(prefix, output_index)
    with h5py.File(filename, "r") as handle:
        value = handle.attrs[attribute]
    return value.decode("utf-8") if isinstance(value, bytes) else str(value)


def h5_dataset(prefix: Path, output_index: int, dataset: str) -> tuple[tuple[int, ...], list[float]]:
    filename = output_path(prefix, output_index)
    with h5py.File(filename, "r") as handle:
        data = handle[dataset][()]
    dims = tuple(int(dim) for dim in data.shape)
    values = [float(value) for value in data.reshape(-1)]
    return dims, values


def stitched_conserved(prefix: Path, output_index: int) -> tuple[np.ndarray, tuple[float, float, float], tuple[float, float, float]]:
    filename = output_path(prefix, output_index)
    with h5py.File(filename, "r") as handle:
        blocks = sorted(handle["blocks"].values(), key=lambda group: int(group.attrs["gid"]))
        if not blocks:
            raise ValueError(f"no blocks found in {filename}")

        sample = blocks[0]["conserved"][()]
        if sample.ndim != 4:
            raise ValueError(f"expected 4D conserved dataset, got {sample.shape}")

        active_nx1 = int(setting_value("BLOCK_NX1"))
        active_nx2 = int(setting_value("BLOCK_NX2"))
        active_nx3 = int(setting_value("BLOCK_NX3"))
        total_nx1 = sample.shape[-1]
        total_nx2 = sample.shape[-2]
        total_nx3 = sample.shape[-3]
        nghost_x1 = (total_nx1 - active_nx1) // 2
        nghost_x2 = (total_nx2 - active_nx2) // 2
        nghost_x3 = (total_nx3 - active_nx3) // 2

        logicals = [
            (
                int(group.attrs["logical_i"]),
                int(group.attrs["logical_j"]),
                int(group.attrs["logical_k"]),
            )
            for group in blocks
        ]
        block_counts = (
            max(logical[0] for logical in logicals) + 1,
            max(logical[1] for logical in logicals) + 1,
            max(logical[2] for logical in logicals) + 1,
        )
        stitched = np.empty(
            (
                sample.shape[0],
                block_counts[2] * active_nx3,
                block_counts[1] * active_nx2,
                block_counts[0] * active_nx1,
            ),
            dtype=float,
        )
        lower = [float("inf"), float("inf"), float("inf")]
        upper = [float("-inf"), float("-inf"), float("-inf")]

        for group, logical in zip(blocks, logicals):
            data = group["conserved"][()]
            active = data[
                :,
                nghost_x3 : nghost_x3 + active_nx3,
                nghost_x2 : nghost_x2 + active_nx2,
                nghost_x1 : nghost_x1 + active_nx1,
            ]
            i0 = logical[0] * active_nx1
            j0 = logical[1] * active_nx2
            k0 = logical[2] * active_nx3
            stitched[:, k0 : k0 + active_nx3, j0 : j0 + active_nx2, i0 : i0 + active_nx1] = active

            lower[0] = min(lower[0], float(group.attrs["x1min"]))
            lower[1] = min(lower[1], float(group.attrs["x2min"]))
            lower[2] = min(lower[2], float(group.attrs["x3min"]))
            upper[0] = max(upper[0], float(group.attrs["x1max"]))
            upper[1] = max(upper[1], float(group.attrs["x2max"]))
            upper[2] = max(upper[2], float(group.attrs["x3max"]))

    return stitched, (lower[0], lower[1], lower[2]), (upper[0], upper[1], upper[2])


def active_line_density_velocity_pressure(prefix: Path, output_index: int) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    conserved, _, _ = stitched_conserved(prefix, output_index)
    if conserved.shape[1] != 1 or conserved.shape[2] != 1:
        raise ValueError(f"expected 1D stitched output, got {conserved.shape}")

    density = conserved[0, 0, 0, :]
    momentum = conserved[1, 0, 0, :]
    total_energy = conserved[-1, 0, 0, :]
    velocity = momentum / density
    gamma = 5.0 / 3.0
    pressure = np.maximum((total_energy - 0.5 * density * velocity * velocity) * (gamma - 1.0), 0.0)
    return density, velocity, pressure


def max_abs_diff(a: np.ndarray, b: np.ndarray) -> float:
    return float(np.max(np.abs(a - b)))
## @endcond
