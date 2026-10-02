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
from dataclasses import dataclass

import numpy as np

from scripts.utils import regression_logging


REPO_ROOT = Path(__file__).resolve().parents[4]
ARTIFACTS_DIR = REPO_ROOT / "artifacts"
VIS_ARTIFACTS_DIR = ARTIFACTS_DIR / "vis"
REGRESSION_COVERAGE_DIR = ARTIFACTS_DIR / "coverage" / "regression"
REGRESSION_ROOT = REPO_ROOT / "tests" / "regression"
INPUTS_DIR = REPO_ROOT / "inputs"
SETTINGS_PATH = REGRESSION_ROOT / "settings.mk"
DEFAULT_SETTINGS_PATH = REPO_ROOT / "inputs" / "sod.mk"
BIN_DIR = REGRESSION_ROOT / "bin"
OBJ_DIR = REGRESSION_ROOT / "obj"
TMP_DIR = REGRESSION_ROOT / "tmp"
EXECUTABLE = BIN_DIR / "streamline"

try:
    import h5py  # type: ignore
except ModuleNotFoundError as exc:  # pragma: no cover - environment-dependent
    raise ModuleNotFoundError("h5py is required for regression tests") from exc


_LOGGER = regression_logging.get_logger("streamline")
PRESERVED_SETTINGS_KEYS = (
    "COMPILER_CHOICE",
    "EXTRA_CPPFLAGS",
    "EXTRA_CXXFLAGS",
    "EXTRA_LDFLAGS",
    "EXTRA_LDLIBS",
)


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


def coverage_artifact_dir() -> Path:
    if REGRESSION_COVERAGE_DIR.exists():
        shutil.rmtree(REGRESSION_COVERAGE_DIR)
    REGRESSION_COVERAGE_DIR.mkdir(parents=True, exist_ok=True)
    return REGRESSION_COVERAGE_DIR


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


def overlay_settings(contents: str, updates: dict[str, str]) -> str:
    updated = contents
    for key, value in updates.items():
        updated = upsert_setting(updated, key, value)
    return updated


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
    preserved_values = {
        key: optional_setting_value(key)
        for key in PRESERVED_SETTINGS_KEYS
    }
    if preserved_values["COMPILER_CHOICE"] is None:
        preserved_values["COMPILER_CHOICE"] = infer_default_compiler_choice()
    contents = source.read_text(encoding="utf-8")
    updates = {key: value for key, value in preserved_values.items() if value is not None}
    SETTINGS_PATH.write_text(overlay_settings(contents, updates), encoding="utf-8")


def enable_coverage_settings(contents: str) -> str:
    return overlay_settings(
        contents,
        {
            "EXTRA_CXXFLAGS": "--coverage",
            "EXTRA_LDFLAGS": "--coverage",
        },
    )


@dataclass(frozen=True)
class CoverageEntry:
    path: str
    percent: float
    lines: int


@dataclass(frozen=True)
class RuntimeMetric:
    """Active solver runtime for one executable invocation."""

    seconds: float
    ranks: int

    @property
    def rank_minutes(self) -> float:
        return self.seconds * self.ranks / 60.0


_RUNTIME_METRICS: list[RuntimeMetric] = []
_ACTIVE_RUNTIME_PATTERN = re.compile(
    r"active-s:\s*(?P<seconds>[0-9.eE+-]+).*?"
    r"active-rank-minutes:\s*(?P<rank_minutes>[0-9.eE+-]+)"
)


def reset_runtime_metrics() -> None:
    """Discard active runtime metrics collected for the current regression test."""
    _RUNTIME_METRICS.clear()


def runtime_metrics() -> tuple[RuntimeMetric, ...]:
    """Return active runtime metrics collected for the current regression test."""
    return tuple(_RUNTIME_METRICS)


def _record_runtime_metric(output: str, ranks: int) -> None:
    match = _ACTIVE_RUNTIME_PATTERN.search(output)
    if match is not None:
        _RUNTIME_METRICS.append(RuntimeMetric(float(match.group("seconds")), ranks))


@dataclass
class CoverageAccumulator:
    executable_lines: dict[str, set[int]]
    hit_counts: dict[str, dict[int, int]]


def _coverage_source_candidates() -> list[Path]:
    return sorted(path for path in REPO_ROOT.glob("src/**/*.cpp") if path.name != "problem.cpp")


def create_coverage_accumulator() -> CoverageAccumulator:
    return CoverageAccumulator(executable_lines={}, hit_counts={})


def _parse_gcov_line(line: str) -> tuple[str, int, str] | None:
    match = re.match(r"^\s*([^:]+):\s*([0-9]+):(.*)$", line)
    if match is None:
        return None
    return match.group(1).strip(), int(match.group(2)), match.group(3)


def _gcov_output_name(source_path: str) -> str:
    return source_path.replace("/", "#") + ".gcov"


def collect_coverage_snapshot(accumulator: CoverageAccumulator) -> None:
    for source_path in _coverage_source_candidates():
        existing_reports = {path.name for path in REPO_ROOT.glob("*.gcov")}
        try:
            run_command(
                "gcov",
                "-p",
                "-r",
                "-o",
                str(OBJ_DIR),
                str(source_path.relative_to(REPO_ROOT)),
                logger=get_logger(),
                output_level=logging.INFO,
            )
        except subprocess.CalledProcessError:
            continue

        snapshot_files: list[Path] = []
        for gcov_path in REPO_ROOT.glob("*.gcov"):
            if gcov_path.name in existing_reports:
                continue
            snapshot_files.append(gcov_path)

        for gcov_path in snapshot_files:
            parsed_lines = gcov_path.read_text(encoding="utf-8").splitlines()
            source_name: str | None = None
            for raw_line in parsed_lines:
                parsed = _parse_gcov_line(raw_line)
                if parsed is None:
                    continue
                _, line_number, text = parsed
                if line_number == 0 and text.startswith("Source:"):
                    source_name = text.removeprefix("Source:")
                    break

            if source_name is None or not source_name.startswith("src/"):
                gcov_path.unlink()
                continue

            executable = accumulator.executable_lines.setdefault(source_name, set())
            hits = accumulator.hit_counts.setdefault(source_name, {})
            for raw_line in parsed_lines:
                parsed = _parse_gcov_line(raw_line)
                if parsed is None:
                    continue
                prefix, line_number, _ = parsed
                if line_number <= 0:
                    continue
                if prefix == "-":
                    continue
                executable.add(line_number)
                if prefix == "#####":
                    hits.setdefault(line_number, 0)
                    continue
                try:
                    count = int(prefix)
                except ValueError:
                    continue
                hits[line_number] = hits.get(line_number, 0) + count

            gcov_path.unlink()


def generate_coverage_report(accumulator: CoverageAccumulator) -> tuple[Path, list[CoverageEntry]]:
    report_dir = coverage_artifact_dir()
    entries: list[CoverageEntry] = []

    for source_name in sorted(accumulator.executable_lines):
        source_file = REPO_ROOT / source_name
        if not source_file.exists():
            continue
        executable = accumulator.executable_lines[source_name]
        hits = accumulator.hit_counts.get(source_name, {})
        covered_lines = sum(1 for line_number in executable if hits.get(line_number, 0) > 0)
        instrumented_lines = len(executable)
        percent = (100.0 * covered_lines / instrumented_lines) if instrumented_lines else 0.0
        entries.append(CoverageEntry(path=source_name, percent=percent, lines=instrumented_lines))

        merged_lines: list[str] = [
            f"        -:    0:Source:{source_name}",
            "        -:    0:Runs:merged",
            "        -:    0:Programs:merged",
        ]
        for line_number, source_line in enumerate(source_file.read_text(encoding="utf-8").splitlines(), start=1):
            if line_number not in executable:
                prefix = "-"
            else:
                count = hits.get(line_number, 0)
                prefix = str(count) if count > 0 else "#####"
            merged_lines.append(f"{prefix:>9}: {line_number:>4}:{source_line}")
        (report_dir / _gcov_output_name(source_name)).write_text(
            "\n".join(merged_lines) + "\n",
            encoding="utf-8",
        )

    entries.sort(key=lambda entry: entry.path)
    summary_path = report_dir / "summary.md"
    total_lines = sum(entry.lines for entry in entries)
    weighted_percent = (
        sum(entry.percent * entry.lines for entry in entries) / total_lines
        if total_lines
        else 0.0
    )
    lines = [
        "# Regression Coverage Report",
        "",
        f"- Files: {len(entries)}",
        f"- Total instrumented lines: {total_lines}",
        f"- Weighted line coverage: {weighted_percent:.2f}%",
        "",
        "| File | Line Coverage | Instrumented Lines |",
        "| --- | ---: | ---: |",
    ]
    lines.extend(
        f"| `{entry.path}` | {entry.percent:.2f}% | {entry.lines} |"
        for entry in entries
    )
    summary_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return summary_path, entries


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
    runtime_ranks: int | None = None,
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
    if return_code == 0 and runtime_ranks is not None:
        _record_runtime_metric(output, runtime_ranks)
    if return_code != 0:
        active_logger.error("command failed with exit code %s: %s", return_code, command_text)
        raise subprocess.CalledProcessError(return_code, args, output=output)
    return output


def build() -> str:
    run_command(*make_args("clean"), output_level=regression_logging.MAKE_LEVEL)
    return run_command(*make_args(), output_level=regression_logging.MAKE_LEVEL)


def variant_executable(name: str) -> Path:
    return BIN_DIR / f"streamline_{name}"


def save_built_executable(name: str) -> Path:
    destination = variant_executable(name)
    shutil.copy2(EXECUTABLE, destination)
    return destination


def run_binary(*args: str, executable: Path | None = None) -> str:
    command = ["env", "OMPI_MCA_btl=self", str(executable or EXECUTABLE), *args]
    return run_command(
        *command, output_level=regression_logging.STREAMLINE_LEVEL, runtime_ranks=1
    )


def run_mpi_binary(ranks: int, *args: str, executable: Path | None = None) -> str:
    command = [
        "mpirun", "--oversubscribe", "-n", str(ranks),
        str(executable or EXECUTABLE), *args,
    ]
    return run_command(
        *command,
        output_level=regression_logging.STREAMLINE_LEVEL,
        runtime_ranks=ranks,
    )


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


def validate_hdf5_contract(path: Path) -> dict[str, object]:
    """Validate the metadata and per-block shape contract of one snapshot."""
    required_root = {
        "stream_dim", "nvar", "step", "time", "nranks", "problem", "flux",
        "block_index_scheme",
    }
    required_block = {
        "gid", "logical_i", "logical_j", "logical_k", "x1min", "x1max",
        "x2min", "x2max", "x3min", "x3max",
    }
    with h5py.File(path, "r") as handle:
        missing_root = sorted(required_root - set(handle.attrs))
        if missing_root:
            raise ValueError(f"missing root HDF5 attributes: {', '.join(missing_root)}")
        if "blocks" not in handle:
            raise ValueError("missing HDF5 /blocks group")
        block_groups = list(handle["blocks"].values())
        if not block_groups:
            raise ValueError("HDF5 /blocks group is empty")
        stream_dim = int(handle.attrs["stream_dim"])
        nvar = int(handle.attrs["nvar"])
        if stream_dim not in (1, 2, 3) or nvar <= 0:
            raise ValueError(f"invalid HDF5 dimensions: stream_dim={stream_dim} nvar={nvar}")
        gids: list[int] = []
        logicals: list[tuple[int, int, int]] = []
        block_bounds: list[tuple[tuple[int, int, int], tuple[float, ...]]] = []
        shape: tuple[int, ...] | None = None
        for group in block_groups:
            missing_block = sorted(required_block - set(group.attrs))
            if missing_block:
                raise ValueError(
                    f"missing block HDF5 attributes: {', '.join(missing_block)}"
                )
            if "conserved" not in group:
                raise ValueError("block is missing conserved dataset")
            dataset = group["conserved"]
            if dataset.ndim != 4 or not np.issubdtype(dataset.dtype, np.floating):
                raise ValueError(
                    f"conserved dataset has incompatible type/shape: {dataset.dtype} {dataset.shape}"
                )
            if dataset.shape[0] != nvar:
                raise ValueError(
                    f"conserved dataset variable count {dataset.shape[0]} does not match nvar={nvar}"
                )
            if shape is None:
                shape = tuple(int(value) for value in dataset.shape)
            elif tuple(dataset.shape) != shape:
                raise ValueError("conserved datasets have incompatible shapes")
            gids.append(int(group.attrs["gid"]))
            logical = tuple(int(group.attrs[key]) for key in ("logical_i", "logical_j", "logical_k"))
            if any(value < 0 for value in logical):
                raise ValueError(f"block logical indices must be nonnegative: {logical}")
            logicals.append(logical)
            bounds = tuple(
                float(group.attrs[key])
                for key in ("x1min", "x1max", "x2min", "x2max", "x3min", "x3max")
            )
            if not all(np.isfinite(value) for value in bounds):
                raise ValueError(f"block bounds must be finite: {bounds}")
            if any(bounds[2 * axis] >= bounds[(2 * axis) + 1] for axis in range(3)):
                raise ValueError(f"block lower bounds must be below upper bounds: {bounds}")
            block_bounds.append((logical, bounds))
        if sorted(gids) != list(range(len(gids))):
            raise ValueError("block gids are not compact and unique")
        if len(set(logicals)) != len(logicals):
            raise ValueError("block logical indices are not unique")
        block_counts = tuple(max(logical[axis] for logical in logicals) + 1 for axis in range(3))
        expected_logicals = {
            (i, j, k)
            for k in range(block_counts[2])
            for j in range(block_counts[1])
            for i in range(block_counts[0])
        }
        if set(logicals) != expected_logicals:
            raise ValueError("block logical indices do not form a complete rectangular mesh")
        return {
            "block_count": len(block_groups),
            "block_counts": block_counts,
            "shape": shape,
            "gids": tuple(sorted(gids)),
            "logicals": tuple(sorted(logicals)),
            "block_bounds": tuple(sorted(block_bounds)),
        }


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


def active_line_density_velocity_pressure(
    prefix: Path, output_index: int, axis: int = 0
) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    conserved, _, _ = stitched_conserved(prefix, output_index)
    dimensions = [conserved.shape[3], conserved.shape[2], conserved.shape[1]]
    selectors = [0, 0, 0]
    for index, size in enumerate(dimensions):
        if index != axis:
            selectors[2 - index] = size // 2
    selectors[2 - axis] = slice(None)
    selected = conserved[(slice(None), *selectors)]
    density, velocities, pressure = primitive_fields(selected)
    velocity = velocities[axis]
    return density, velocity, pressure


def primitive_fields(
    conserved: np.ndarray, gamma: float = 5.0 / 3.0
) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Convert a conserved field array into density, velocities, and pressure."""
    if conserved.ndim < 1 or conserved.shape[0] < 3:
        raise ValueError("conserved fields must have a leading variable dimension")
    density = np.asarray(conserved[0], dtype=float)
    if np.any(density <= 0.0) or not np.all(np.isfinite(density)):
        raise ValueError("density must be finite and positive")
    momenta = np.asarray(conserved[1:-1], dtype=float)
    velocities = momenta / density
    kinetic = 0.5 * density * np.sum(velocities * velocities, axis=0)
    pressure = (np.asarray(conserved[-1], dtype=float) - kinetic) * (gamma - 1.0)
    return density, velocities, pressure


def max_abs_diff(a: np.ndarray, b: np.ndarray) -> float:
    return float(np.max(np.abs(a - b)))


@dataclass(frozen=True)
class DifferenceReport:
    max_abs: float
    location: tuple[int, ...]


def max_abs_diff_report(a: np.ndarray, b: np.ndarray) -> DifferenceReport:
    """Return the maximum absolute difference and its array index."""
    if a.shape != b.shape:
        raise ValueError(f"cannot compare arrays with shapes {a.shape} and {b.shape}")
    if a.size == 0:
        raise ValueError("cannot compare empty arrays")
    difference = np.abs(a - b)
    flat_index = int(np.argmax(difference))
    location = tuple(int(index) for index in np.unravel_index(flat_index, difference.shape))
    return DifferenceReport(max_abs=float(difference[location]), location=location)
## @endcond
