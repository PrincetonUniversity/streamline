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


def h5_attribute(prefix: Path, output_index: int, attribute: str) -> str:
    filename = prefix.parent / f"{prefix.name}_out{output_index:04d}.h5"
    output = run_command("h5dump", "-a", f"/{attribute}", str(filename))
    match = re.search(r'\(0\): "([^"]+)"', output)
    if match is None:
        raise ValueError(f"could not parse attribute {attribute} from {filename}")
    return match.group(1)
