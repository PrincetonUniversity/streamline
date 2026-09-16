#!/usr/bin/env python3
## @file
## Build helper for the local pybind11 extension used by the Python test surface.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import argparse
import importlib.util
import os
import re
import shlex
import shutil
import subprocess
import sys
import sysconfig
import tempfile
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[1]
SETTINGS_PATH = REPO_ROOT / "settings.mk"
DEFAULT_SETTINGS_PATH = REPO_ROOT / "inputs" / "sod.mk"
BINDINGS_SOURCE = REPO_ROOT / "python_bindings" / "streamline_hydro_pybind.cpp"
HYDRO_SOURCE = REPO_ROOT / "src" / "hydro.cpp"
FLUX_SOURCE_DIR = REPO_ROOT / "src" / "flux"
BUILD_DIR = REPO_ROOT / "build" / "pybind11"
MODULE_NAME = "_streamline_hydro"


def require_module(name: str) -> None:
    if importlib.util.find_spec(name) is None:
        raise ModuleNotFoundError(
            f"{name} is required to build the pybind11 module. "
            f"Install it in the active Python environment and retry."
        )


def python_library_flag(library_name: str) -> str | None:
    if "/" in library_name or not library_name.startswith("lib"):
        return None
    for suffix in (".dylib", ".so", ".a", ".dll.a", ".lib"):
        if library_name.endswith(suffix):
            return f"-l{library_name[3:-len(suffix)]}"
    stem, _dot, _suffix = library_name[3:].partition(".")
    if stem:
        return f"-l{stem}"
    return None


def read_settings() -> dict[str, str]:
    settings: dict[str, str] = {}
    pattern = re.compile(r"^([A-Z0-9_]+)\s*=\s*(.+)$")
    settings_path = SETTINGS_PATH if SETTINGS_PATH.exists() else DEFAULT_SETTINGS_PATH
    for line in settings_path.read_text(encoding="utf-8").splitlines():
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        match = pattern.match(stripped)
        if match is not None:
            settings[match.group(1)] = match.group(2).strip()
    return settings


def compile_flags(settings: dict[str, str]) -> list[str]:
    return [
        "-O3",
        "-std=c++20",
        "-fPIC",
        "-Wall",
        "-Wextra",
        "-Wconversion",
        "-Werror",
        f"-DSTREAM_DIM={settings.get('STREAM_DIM', '2')}",
        "-DSTREAM_GPU=0",
        f"-DBLOCK_NX1={settings.get('BLOCK_NX1', '64')}",
        f"-DBLOCK_NX2={settings.get('BLOCK_NX2', '64')}",
        f"-DBLOCK_NX3={settings.get('BLOCK_NX3', '32')}",
        f"-DSIM_NX1={settings.get('SIM_NX1', '128')}",
        f"-DSIM_NX2={settings.get('SIM_NX2', '128')}",
        f"-DSIM_NX3={settings.get('SIM_NX3', '32')}",
    ]


def flux_source(settings: dict[str, str]) -> Path:
    flux_solver = settings.get("FLUX_SOLVER", "hllc")
    if flux_solver not in {"hllc", "llf"}:
        raise ValueError(f"unsupported FLUX_SOLVER={flux_solver}")
    return FLUX_SOURCE_DIR / f"flux_{flux_solver}.cpp"


def pybind11_include() -> list[str]:
    require_module("pybind11")
    command = [sys.executable, "-m", "pybind11", "--includes"]
    completed = subprocess.run(
        command,
        cwd=REPO_ROOT,
        check=True,
        capture_output=True,
        text=True,
    )
    includes = shlex.split(completed.stdout.strip())
    if not includes:
        raise RuntimeError("pybind11 did not report any include flags")
    return includes


def linker_flags_from_command(command: str) -> list[str]:
    flags = shlex.split(command)
    if not flags:
        raise RuntimeError("Python linker command was empty")
    if shutil.which(flags[0]) is not None:
        return flags[1:]
    return flags


def python_extension_link_flags() -> list[str]:
    for variable in ("LDCXXSHARED", "LDSHARED"):
        value = sysconfig.get_config_var(variable)
        if isinstance(value, str) and value:
            return linker_flags_from_command(value)
    return []


def python_link_flags() -> list[str]:
    flags: list[str] = []
    libdir = sysconfig.get_config_var("LIBDIR")
    libpl = sysconfig.get_config_var("LIBPL")
    if libdir:
        flags.append(f"-L{libdir}")
    if libpl and libpl != libdir:
        flags.append(f"-L{libpl}")

    ldlibrary = sysconfig.get_config_var("LDLIBRARY")
    library = sysconfig.get_config_var("LIBRARY")
    if isinstance(ldlibrary, str) and ldlibrary:
        link_flag = python_library_flag(ldlibrary)
        if link_flag is not None:
            flags.append(link_flag)
    elif isinstance(library, str) and library and library.startswith("lib"):
        link_flag = python_library_flag(library)
        if link_flag is not None:
            flags.append(link_flag)

    for variable in ("LINKFORSHARED", "LIBS", "SYSLIBS"):
        value = sysconfig.get_config_var(variable)
        if isinstance(value, str) and value:
            for flag in shlex.split(value):
                if flag.startswith("-Wl,-stack_size"):
                    continue
                flags.append(flag)

    deduped: list[str] = []
    seen: set[str] = set()
    for flag in flags:
        if flag not in seen:
            seen.add(flag)
            deduped.append(flag)
    flags = deduped
    if not flags:
        raise RuntimeError("failed to determine Python linker flags from sysconfig")
    return flags


def python_extension_suffix() -> str:
    suffix = sysconfig.get_config_var("EXT_SUFFIX")
    if not suffix:
        raise RuntimeError("failed to determine Python extension suffix")
    return suffix


def should_symlink_output(output_path: Path) -> bool:
    return sys.platform == "darwin" and "CloudStorage" in output_path.parts


def resolve_output_paths(output_dir: Path) -> tuple[Path, Path]:
    output_path = output_dir / f"{MODULE_NAME}{python_extension_suffix()}"
    if not should_symlink_output(output_path):
        return output_path, output_path

    temp_output_dir = Path(tempfile.gettempdir()) / "streamline-pybind11"
    temp_output_dir.mkdir(parents=True, exist_ok=True)
    temp_output_path = temp_output_dir / output_path.name
    return output_path, temp_output_path


def remove_stale_outputs(output_dir: Path, keep_path: Path) -> None:
    for candidate in output_dir.glob(f"{MODULE_NAME}*.so"):
        if candidate == keep_path:
            continue
        candidate.unlink()


def build(output_dir: Path) -> Path:
    require_module("numpy")
    include_flags = pybind11_include()
    extension_link_flags = python_extension_link_flags()
    if extension_link_flags:
        link_flags = extension_link_flags
    else:
        link_flags = ["-shared", "-fPIC", *python_link_flags()]
    settings = read_settings()
    selected_flux_source = flux_source(settings)
    compiler = os.environ.get("CXX")
    if not compiler:
        for candidate in ("c++", "clang++", "g++"):
            if shutil.which(candidate):
                compiler = candidate
                break
    if compiler is None:
        raise RuntimeError("no C++ compiler found in PATH")
    output_dir.mkdir(parents=True, exist_ok=True)
    output_path, build_output_path = resolve_output_paths(output_dir)
    remove_stale_outputs(output_dir, output_path)
    numpy_include = subprocess.run(
        [sys.executable, "-c", "import numpy; print(numpy.get_include())"],
        cwd=REPO_ROOT,
        check=True,
        capture_output=True,
        text=True,
    ).stdout.strip()
    command = [
        compiler,
        *compile_flags(settings),
        *include_flags,
        f"-I{numpy_include}",
        f"-I{REPO_ROOT / 'src'}",
        str(BINDINGS_SOURCE),
        str(HYDRO_SOURCE),
        str(selected_flux_source),
        *link_flags,
        "-o",
        str(build_output_path),
    ]
    subprocess.run(command, cwd=REPO_ROOT, check=True)
    if build_output_path != output_path:
        if output_path.exists() or output_path.is_symlink():
            output_path.unlink()
        output_path.symlink_to(build_output_path)
    return output_path


def main() -> int:
    parser = argparse.ArgumentParser(description="Build the local streamline pybind11 module.")
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=BUILD_DIR,
        help="Directory that will receive the compiled extension.",
    )
    args = parser.parse_args()

    path = build(args.output_dir.resolve())
    print(path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
## @endcond
