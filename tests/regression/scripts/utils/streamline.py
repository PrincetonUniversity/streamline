from __future__ import annotations

import re
import shutil
import subprocess
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[4]
REGRESSION_ROOT = REPO_ROOT / "tests" / "regression"
INPUTS_DIR = REPO_ROOT / "inputs"
SETTINGS_PATH = REPO_ROOT / "settings.mk"
BIN_DIR = REGRESSION_ROOT / "bin"
OBJ_DIR = REGRESSION_ROOT / "obj"
TMP_DIR = REGRESSION_ROOT / "tmp"
EXECUTABLE = BIN_DIR / "streamline"

try:
    import h5py  # type: ignore
except ModuleNotFoundError as exc:  # pragma: no cover - environment-dependent
    raise ModuleNotFoundError("h5py is required for regression tests") from exc


def read_settings_text() -> str:
    return SETTINGS_PATH.read_text(encoding="utf-8")


def restore_settings_text(contents: str) -> None:
    SETTINGS_PATH.write_text(contents, encoding="utf-8")


def restore_default_settings() -> None:
    apply_input_preset("sod")


def reset_runtime_dirs() -> None:
    BIN_DIR.mkdir(parents=True, exist_ok=True)
    OBJ_DIR.mkdir(parents=True, exist_ok=True)
    TMP_DIR.mkdir(parents=True, exist_ok=True)


def clean_runtime_dirs() -> None:
    for path in (BIN_DIR, OBJ_DIR, TMP_DIR):
        if path.exists():
            shutil.rmtree(path)
    reset_runtime_dirs()


def apply_input_preset(name: str) -> None:
    source = INPUTS_DIR / f"{name}.mk"
    SETTINGS_PATH.write_text(source.read_text(encoding="utf-8"), encoding="utf-8")


def setting_value(key: str) -> str:
    pattern = re.compile(rf"^{re.escape(key)}\s*=\s*(.+)$", re.MULTILINE)
    match = pattern.search(read_settings_text())
    if match is None:
        raise KeyError(f"missing setting: {key}")
    return match.group(1).strip()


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
        f"EXE_DIR={BIN_DIR}/",
        f"OBJ_DIR={OBJ_DIR}/",
        *extra,
    ]


def run_command(*args: str) -> str:
    completed = subprocess.run(
        args,
        cwd=REPO_ROOT,
        check=True,
        capture_output=True,
        text=True,
    )
    return completed.stdout + completed.stderr


def build() -> str:
    run_command(*make_args("clean"))
    return run_command(*make_args())


def run_binary(*args: str) -> str:
    command = ["env", "OMPI_MCA_btl=self", str(EXECUTABLE), *args]
    return run_command(*command)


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


def active_line_density_velocity_pressure(prefix: Path, output_index: int) -> tuple[list[float], list[float], list[float]]:
    dims, values = h5_dataset(prefix, output_index, "/blocks/block_0000/conserved")
    if len(dims) != 4:
        raise ValueError(f"expected 4D conserved dataset, got {dims}")
    if dims[1] != 1 or dims[2] != 1:
        raise ValueError(f"expected 1D single-block output, got {dims}")

    nvar, _, _, total_nx1 = dims
    nghost = (total_nx1 - int(setting_value("BLOCK_NX1"))) // 2
    active_nx1 = total_nx1 - 2 * nghost
    var_stride = dims[1] * dims[2] * dims[3]

    def component(index: int) -> list[float]:
        start = index * var_stride + nghost
        return values[start : start + active_nx1]

    density = component(0)
    momentum = component(1)
    total_energy = component(nvar - 1)
    velocity = [mom / rho for rho, mom in zip(density, momentum)]
    gamma = 5.0 / 3.0
    pressure = [
        max((energy - 0.5 * rho * vel * vel) * (gamma - 1.0), 0.0)
        for rho, vel, energy in zip(density, velocity, total_energy)
    ]
    return density, velocity, pressure
