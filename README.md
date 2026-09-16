# streamline

[![CI](https://github.com/PrincetonUniversity/streamline/actions/workflows/ci.yml/badge.svg)](https://github.com/PrincetonUniversity/streamline/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg?logo=c%2B%2B)](https://en.cppreference.com/w/cpp/20)
[![Princeton RC Badge](https://img.shields.io/badge/Princeton_RC-2026--Current-%23F58025.svg?logo=data:image/svg+xml;base64,PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIGlkPSJMYXllcl8xIiB2aWV3Qm94PSIwIDAgMzkyLjkgNTAwIj48ZGVmcz48c3R5bGU+LmNscy0xLC5jbHMtM3tzdHJva2Utd2lkdGg6MH0uY2xzLTN7ZmlsbDojZmZmfTwvc3R5bGU+PC9kZWZzPjxwYXRoIGQ9Ik0zODIgMjExYzE3LTgwIDktMTM4IDktMTM4QzI1OCAxMDkgMTk2IDAgMTk2IDBTMTM1IDEwOSAyIDczYzAgMC05IDU4IDkgMTM4aDM3MVoiIGNsYXNzPSJjbHMtMSIvPjxwYXRoIGQ9Ik0xMSAyMTFhNDgxIDQ4MSAwIDAgMCAxODUgMjg5IDU0NSA1NDUgMCAwIDAgMTM0LTE1M2MyOC00OCA0My05NSA1Mi0xMzZIMTFaIiBzdHlsZT0iZmlsbDojZjU4MDI1O3N0cm9rZS13aWR0aDowIi8+PHBhdGggZD0iTTE5NiAyMTggNjMgMzQ3YzEyIDIxIDI2IDQzIDQzIDY0bDkwLTg5IDkxIDg5YzE3LTIxIDMxLTQzIDQzLTY0TDE5NiAyMThaIiBjbGFzcz0iY2xzLTEiLz48cGF0aCBkPSJtMTc2IDg2LTE4IDNjLTkgMi0yMCAzLTMwLTF2ODZjNCAzIDExIDMgMTcgM2wzMC00YzctMSAxNC0xIDIwIDNWOTFjLTUtNi0xMi02LTE5LTVaTTIzNSA4OWwtMTktM2MtNi0xLTEzLTEtMTggNXY4NWM2LTQgMTMtNCAxOS0zbDMxIDRjNSAwIDEzIDAgMTctM1Y4OGMtMTAgNC0yMSAzLTMwIDFaIiBjbGFzcz0iY2xzLTMiLz48cGF0aCBkPSJtMTk2IDE5MSAxMC0xdi02YTM0NyAzNDcgMCAwIDAgNzAgMFY5OGwtOC0xdjc4cy0xIDMtNSA0Yy05IDMtMTUgMi0yMyAxbC0xNy0zYy05LTEtMTktNC0yNSA1di0xaC0zdjFjLTItMy00LTQtNi01LTYtMi0xMyAwLTE5IDBsLTE4IDNjLTcgMS0xMyAyLTIyLTEtNC0xLTUtNC02LTRWOTdsLTggMXY4NmM0IDEgMTcgMyAzMCAzIDIwIDAgMzktMyA0MS0zdjZsOSAxWk0xMDUgMTA5aDh2MTZoLTh6TTEwNSAxNTFoOHYxNWgtOHpNMjg4IDEyNWgtOHYtMTZoOHpNMjg4IDE2NmgtOHYtMTVoOHoiIGNsYXNzPSJjbHMtMyIvPjxwYXRoIGQ9Im0xNTIgMTA0LTMgMS01IDEyLTEgMXYtMWwtMy01LTEtNC0yLTMtMi0xdi0xaDh2MWwtMyAxaDFsMyA5IDMtNyAxLTItMi0xLTEtMWg3djFNMTY3IDExN2gtMTR2LTFoMmwxLTJ2LTlsLTMtMXYtMWgxM3Y0bC0zLTNoLTV2NWgybDItMXYtMWgxdjZoLTFsLTEtM2gtM3Y0bDEgMXYxaDVsMy0zdjRNMTg0IDEwN2gtMWwtMS0yLTItMWgtMnYxMGMwIDIgMSAyIDMgMnYxaC04di0xbDMtMXYtOWwtMS0yaC0ybC0zIDN2LTRoMTR2NE0xNTEgMTMwaC0xbC0xLTItMi0yaC0ydjExbDMgMmgtOGMyIDAgMi0xIDMtMnYtMTFoLTNsLTMgM3YxLTVoMTR2NU0xNjcgMTQwbC03LTFoLTcgMWwyLTF2LTEwYzAtMi0xLTItMi0ydi0xaDEybDEgMXYzaC0xbC0yLTItMS0xaC00djVoMmwxLTEgMS0xaDFsLTEgMyAxIDNoLTFsLTItMi0xLTFoLTF2NmwxIDFoM2wyLTFzMi0xIDItM2gxdjRsLTEgMU0xNzcgMTQwbC0zLTFoLTJ2LTRoMWwxIDIgMyAyIDItMSAxLTJ2LTFsLTItMS0zLTEtMi0yLTEtMmMwLTIgMi00IDQtNGw0IDF2LTFoMXY1aC0xbC0xLTMtMy0xLTIgMiAyIDIgMiAxIDIgMWMyIDEgMiAyIDIgNHMtMiA0LTUgNE0xNTcgMTYyaC0xNHYtMWgybDEtM3YtOGwtMy0yaDEzdjNoLTFsLTItMmgtNXY1aDJsMi0xdi0yaDF2N2wtMS0xLTEtMmgtM3Y1bDEgMWg1bDMtM3Y0TTE3NyAxNDhjLTEgMC0yIDEtMiAzdjExaC0xbC0xMC0xMXY4bDEgMmgydjFoLTd2LTFsMy0xdi05bC0xLTF2LTFsLTItMWg1bDcgOCAyIDJ2LTdsLTEtMi0yLTFoNy0xTTIyNCAxMDRjLTEgMC0yIDAtMiAzdjEwaC0xbC0xMC0xMXY4bDEgMmgydjFoLTd2LTFsMy0xdi04bC0xLTJ2LTFoLTJ2LTFoNWw3IDggMiAydi03bC0xLTJoLTJ2LTFoN3YxTTIzNyAxMDVsLTMtMi0yIDItMiA1IDEgNSAzIDJjMiAwIDMtMSAzLTJsMS01LTEtNW0yIDEwYy0xIDItMyAzLTUgM2wtNS0zLTItNSAyLTVjMi0yIDQtMiA1LTJsNCAxYzIgMSA0IDMgNCA2IDAgMi0xIDQtMyA1TTI2MCAxMDRsLTMgMS01IDEyLTEgMXYtMWwtMy01LTEtNC0yLTMtMi0xdi0xaDh2MWwtMiAxIDMgOSAzLTcgMS0yLTItMS0xLTFoN3YxTTIyMCAxMzBoLTFsLTEtMi0yLTJoLTJ2MTFsMyAyaC04YzIgMCAyLTEgMy0ydi05bC0xLTJoLTJsLTMgM3YxLTVoMTR2NU0yMjggMTI4bC0xIDItMSAzaDRsLTItNW05IDEyaC0xbC0zLTEtMyAxdi0xbDItMS0xLTItMS0yaC00bC0yIDN2MWwyIDFoLTYgMWwyLTEgMS00IDMtNSAxLTJ2LTJoMWwxIDEgMiA2IDIgMyAxIDMgMiAxdjFNMjU5IDE0MGwtNi0xaC0xIDFsMS0ydi0xMGwtMyA2LTEgMy0xIDNoLTFsLTEtMi01LTExdjEwYzAgMiAxIDMgMyAzdjFoLTFsLTMtMWgtM2wyLTEgMS0ydi04bC0xLTJoLTJ2LTFoNmwxIDEgNCA5IDEtMiAzLTYgMS0yaDV2MWwtMiAxdjhsMSA0aDF2MU0yMjAgMTUyaC0xbC0xLTItMy0xaC0xdjEwYzAgMiAxIDIgMyAydjFoLTh2LTFsMi0xdi0xMWgtMmwtMyAzaC0xdi00aDE1djRNMjM3IDE0OGwtMiAyLTYgMTJoLTFsLTItNi0yLTQtMS0yLTItMmg3bC0yIDF2MWw0IDkgMy03di0ybC0yLTJoNk0yNTkgMTYyaC03di0xaDFsMS0ydi0xMGwtMyA3LTEgMi0xIDNoLTFjLTEgMCAwIDAgMCAwbC0xLTItNS0xMHY5YzAgMiAxIDMgMyAzdjFoLTZ2LTFsMi0xdi0xMWwtMi0xaDZsNCAxMCAxLTIgMy03IDEtMWg1bC0yIDF2OWwxIDNoMXYxIiBjbGFzcz0iY2xzLTEiLz48L3N2Zz4=&labelColor=%235A575B)](https://researchcomputing.princeton.edu/)

`streamline` is a block-structured C++20 hydrodynamics solver (largely inspired by `Athena++`) with MPI parallelism, HDF5 output, optional Python bindings, and a small regression-test harness.

## License

This project is licensed under the MIT License. See the [LICENSE](LICENSE) file for details.

## Code of Conduct

Please see the [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) file for details on how to interact with this project in a way that is respectful and beneficial to the community.

## Contributing

We welcome contributions to the streamline repository! Please see the [CONTRIBUTING.md](CONTRIBUTING.md) for guidelines on how to contribute in a way that is respectful and beneficial to the community.

Streamline has been heavily *vibe-coded*, with substantial AI assistance in its
development. AI-assisted contributions are welcome, but every pull request must
receive meaningful human review before submitting or merging.

## Documentation

Documentation for the `streamline` project can be found at [https://princetonuniversity.github.io/streamline/main/](https://princetonuniversity.github.io/streamline/main/).

## Repository Layout

- `src/`: solver source
- `src/flux/`: flux solver implementations
- `src/pgen/`: problem generators
- `inputs/`: build-time preset configurations
- `tests/regression/`: regression harness
- `tests/python/`: Python binding tests
- `tools/`: build and visualization utilities
- `gen_docs/`: project documentation sources and Doxygen presentation
- `artifacts/`: generated documentation and visualization outputs

## Features

- MPI-parallel structured-mesh hydro solver
- Compile-time selection of problem generator, dimensionality, block size, and flux solver
- HDF5 snapshot output
- pybind11 module for hydro-focused Python tests and tooling
- Regression tests and lightweight self-tests
- Doxygen API documentation

## Requirements

- C++20-capable MPI compiler, exposed as `mpicxx`
- HDF5 with MPI support, with `h5c++` available on `PATH`
- `make`
- Python 3.11+

Useful optional tools:

- `clang-format`
- `clang-tidy`
- `ruff`
- `doxygen`
- `pybind11`, `numpy`, `h5py`, `matplotlib`

Python tooling dependencies are listed in [pyproject.toml](pyproject.toml).

## Build

The build is driven by `Makefile` plus a selected settings file. If a local
`settings.mk` exists, `make` uses it; otherwise it defaults to the public Sod
preset. You can create a local configuration from
[`settings.mk.example`](settings.mk.example), or point `SETUP` at one of the
presets in `inputs/`.

Build with the default configuration:

```bash
make
```

Build with a preset:

```bash
make SETUP=inputs/sod.mk
make SETUP=linear_wave
```

Create a local settings file when you want to customize the default build:

```bash
cp settings.mk.example settings.mk
```

Key compile-time settings come from the selected `.mk` file:

- `PROBLEM_FILE`
- `FLUX_SOLVER`
- `STREAM_DIM`
- `SIM_NX*`
- `BLOCK_NX*`
- `BLOCK_INDEX_SCHEME` (`row_major`, `morton`, `z_order`, or `hilbert`)
- boundary conditions and domain extents

The executable is written to `bin/streamline`.

## Run

Run under MPI as usual for your environment. A minimal example:

```bash
mpiexec -n 2 bin/streamline
```

Useful runtime flags:

- `--final-time <value>`
- `--max-steps <value>`
- `--output-interval <value>`
- `--output-prefix <prefix>`
- `--x1-boundary <periodic|outflow|reflecting>`
- `--x2-boundary <periodic|outflow|reflecting>`
- `--x3-boundary <periodic|outflow|reflecting>`
- `--self-test`

Example:

```bash
mpiexec -n 2 bin/streamline --final-time 0.01 --x1-boundary periodic --output-prefix outputs/sod
```

## Presets

Problem presets live in `inputs/`, including:

- `sod`
- `blast`
- `blast_wave`
- `carbuncle`
- `kelvin_helmholtz`
- `linear_wave`
- `uniform`

For example:

```bash
make SETUP=blast
mpiexec -n 4 bin/streamline
```

## Testing

Run the built-in correctness tests:

```bash
make test
```

Run regression tests:

```bash
make regression
python tests/regression/run_tests.py
python tests/regression/run_tests.py hydro
python tests/regression/run_tests.py --coverage hydro/sod
python tests/regression/run_tests.py --log-level stream hydro/linear_wave
make regression REGRESSION_ARGS=--coverage
```

Run the host-dependent performance benchmark separately:

```bash
make performance
```

This runs the `128^3` three-dimensional Kelvin–Helmholtz benchmark and a
one-dimensional `128`-zone linear-wave benchmark, both for two sound-crossing
times, and reports zone-cycles per second.

The regression runner accepts optional suite names or `suite/test` selectors plus
`--coverage` and `--log-level`:

```bash
python tests/regression/run_tests.py [--coverage] [--log-level LEVEL] [suite ...] [suite/test ...]
```

Supported log levels are:

- `debug`: show all runner, build, and solver output
- `stream`: include solver stdout/stderr plus `make` output
- `info`: include runner progress messages plus `stream` and `make` output
- `make`: include `make` output and warnings/errors; this is the default
- `warning`, `error`, `critical`: only show messages at that threshold or higher

Passing `--coverage` instruments only the regression-specific build under
`tests/regression/bin/` and `tests/regression/obj/`, writes a summary report to
`artifacts/coverage/regression/summary.md`, accumulates coverage across the
selected regression tests for that run, and leaves the main workspace build
untouched.

HDF5 block metadata stores both each block's logical coordinates and the configured
`block_index_scheme`, so `gid` ordering may vary across builds even though stitched
physical layout remains the same.

Useful examples:

```bash
python tests/regression/run_tests.py --log-level make
python tests/regression/run_tests.py --log-level info hydro
python tests/regression/run_tests.py --log-level debug hydro/sod mpi/linwave
```

Run Python binding tests:

```bash
make pybind-test
```

Run all executable test stages with a failure summary. This continues through
later stages after an earlier failure:

```bash
make test-all
```

Run the complete quality gate with an explicit name, including full-tree C++
style checks and documentation checks. This stops at the first failing stage:

```bash
make check-all
```

`make full-test` remains as a compatibility alias for `make check-all`.

## Python Bindings

The repository includes a local pybind11 extension for hydro-focused routines and array conversions.

Build the module:

```bash
make pybind
```

or

```bash
python tools/build_pybind_module.py
```

The built extension is written under `build/pybind11/`. More detail is in [gen_docs/python_bindings.md](gen_docs/python_bindings.md).

## Build Documentation

Generate API docs with Doxygen, including the Python sources under `tools/`,
`tests/`, and `python_bindings`:

```bash
make docs
```

For a faster API-only rebuild that skips visual regression and figure generation,
use:

```bash
make docs-no-vis
```

The visual gallery is not regenerated by `docs-no-vis`; run `make docs` when its
figures need to be refreshed.

The generated output goes under `artifacts/docs/`. Warnings are written to:

- [artifacts/docs/doxygen-warnings.log](artifacts/docs/doxygen-warnings.log)

Rendered HTML is published from GitHub Actions via GitHub Pages for pushes to
`main` and `dev`, plus each published GitHub release tag. The publish workflow
stores each snapshot on the `gh-pages` branch under its own directory, so the
latest branch docs remain available at `main/` and `dev/` while release docs
stay pinned at their tag names.

Enforce documentation coverage in CI or local checks with:

```bash
make docs-check
```

`docs-check` fails when Doxygen reports undocumented symbols, incomplete parameter or return documentation, undocumented enum values, other documentation errors, or when a style-checked source file is missing from the generated Doxygen file list.

Generate visual regression artifacts for the core problem generators with:

```bash
make vis-test
```

The target writes one PNG per core problem generator under `artifacts/vis/`.

## Style

Style checks are wired through the `Makefile`:

```bash
make style
```

That currently runs:

- `ruff`
- `clang-tidy`
- `clang-format` in check mode

Documentation style follows one specific Doxygen rule in this repo:

- Put the authoritative Doxygen block on the out-of-line definition in the `.cpp` file when a function is implemented there.
- Do not duplicate `@param` or `@return` Doxygen blocks on both the declaration and definition for the same symbol.
- If the implementation file owns the Doxygen block, keep the header declaration undecorated or limited to non-Doxygen comments.

This avoids duplicate parameter warnings from Doxygen while keeping the detailed API comment next to the implementation.

To keep Doxygen coverage healthy in this repo:

- Document every public type, function, enum, and enum value exposed from `src/*.hpp`.
- Add `@param` and `@return` tags whenever they apply.
- Keep file-level `@brief` comments on source and header files.
- Document nontrivial internal helpers in `.cpp` files when they encode algorithmic behavior or invariants.
