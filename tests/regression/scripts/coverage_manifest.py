"""Problem-generator coverage manifest used by regression tests.

Each source problem generator is listed once.  A generator may expose more
than one input preset (Sedov is the current example), while aliases remain
explicit in the preset list so the audit can distinguish them.
"""

## @file
## Problem-generator coverage manifest used by regression tests.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class ProblemCoverage:
    source: str
    presets: tuple[str, ...]
    compile_self_test: bool
    evolved: bool
    visual: bool


PROBLEM_COVERAGE: tuple[ProblemCoverage, ...] = (
    ProblemCoverage("blast.cpp", ("blast",), True, True, True),
    ProblemCoverage("blast_wave.cpp", ("blast_wave",), True, True, True),
    ProblemCoverage("carbuncle.cpp", ("carbuncle",), True, True, True),
    ProblemCoverage("double_mach.cpp", ("double_mach",), True, True, True),
    ProblemCoverage(
        "kelvin_helmholtz.cpp",
        ("kelvin_helmholtz", "kh-shear", "kh-slip"),
        True,
        True,
        True,
    ),
    ProblemCoverage("linear_wave.cpp", ("linear_wave",), True, True, True),
    ProblemCoverage("sedov.cpp", ("sedov_octant", "sedov_full"), True, True, False),
    ProblemCoverage("sod.cpp", ("sod",), True, True, True),
    ProblemCoverage("uniform.cpp", ("uniform",), True, True, False),
)


def source_inventory(repo_root: Path) -> set[str]:
    return {path.name for path in (repo_root / "src" / "pgen").glob("*.cpp")}


def manifest_inventory() -> set[str]:
    return {entry.source for entry in PROBLEM_COVERAGE}


def preset_inventory() -> set[str]:
    return {
        preset
        for entry in PROBLEM_COVERAGE
        for preset in entry.presets
    }


def visual_presets() -> tuple[str, ...]:
    return tuple(
        entry.presets[0]
        for entry in PROBLEM_COVERAGE
        if entry.visual
    )


def expected_problem_name(preset: str) -> str:
    """Return the runtime problem identifier expected for an input preset."""
    for entry in PROBLEM_COVERAGE:
        if preset in entry.presets:
            return Path(entry.source).stem
    raise KeyError(f"unregistered input preset: {preset}")


def audit(repo_root: Path) -> list[str]:
    errors: list[str] = []
    entries = list(PROBLEM_COVERAGE)
    sources = [entry.source for entry in entries]
    if len(sources) != len(set(sources)):
        errors.append("manifest contains duplicate source entries")
    if source_inventory(repo_root) != manifest_inventory():
        missing = sorted(source_inventory(repo_root) - manifest_inventory())
        stale = sorted(manifest_inventory() - source_inventory(repo_root))
        if missing:
            errors.append(f"unregistered pgen sources: {', '.join(missing)}")
        if stale:
            errors.append(f"stale pgen manifest sources: {', '.join(stale)}")

    preset_files = {
        path.stem for path in (repo_root / "inputs").glob("*.mk")
    }
    missing_presets = sorted(preset_inventory() - preset_files)
    unregistered_presets = sorted(preset_files - preset_inventory())
    if missing_presets:
        errors.append(f"manifest presets without input files: {', '.join(missing_presets)}")
    if unregistered_presets:
        errors.append(
            f"input presets missing from manifest: {', '.join(unregistered_presets)}"
        )
    return errors

## @endcond
