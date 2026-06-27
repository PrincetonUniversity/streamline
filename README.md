# streamline

`streamline` is a block-structured C++20 hydrodynamics solver (largely inspired by `Athena++`) with MPI parallelism, HDF5 output, optional Python bindings, and a small regression-test harness.

## License

This project is licensed under the MIT License. See the [LICENSE](LICENSE) file for details.

## Code of Conduct

Please see the [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) file for details on how to interact with this project in a way that is respectful and beneficial to the community.

## Contributing

We welcome contributions to the streamline repository! Please see the [CONTRIBUTING.md](CONTRIBUTING.md) for guidelines on how to contribute in a way that is respectful and beneficial to the community.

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

The build is driven by `Makefile` plus a selected settings file. By default, `make` reads `settings.mk`. You can also point `SETUP` at one of the presets in `inputs/`.

Build with the default configuration:

```bash
make
```

Build with a preset:

```bash
make SETUP=inputs/sod.mk
make SETUP=linear_wave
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

Run the built-in smoke tests:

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

Run everything the repo currently wires together:

```bash
make full-test
```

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

## Documentation

Generate API docs with Doxygen, including the Python sources under `tools/`,
`tests/`, and `python_bindings`:

```bash
make docs
```

The generated output goes under `artifacts/docs/`. Warnings are written to:

- [artifacts/docs/doxygen-warnings.log](artifacts/docs/doxygen-warnings.log)

Enforce documentation coverage in CI or local checks with:

```bash
make docs-check
```

`docs-check` fails when Doxygen reports undocumented symbols, incomplete parameter or return documentation, undocumented enum values, other documentation errors, or when a style-checked source file is missing from the generated Doxygen file list.

Generate visual smoke-test artifacts for the core problem generators with:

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

## Repository Layout

- `src/`: solver source
- `src/flux/`: flux solver implementations
- `src/pgen/`: problem generators
- `inputs/`: build-time preset configurations
- `tests/regression/`: regression harness
- `tests/python/`: Python binding tests
- `tools/`: build and visualization utilities
- `gen_docs/`: project documentation sources
- `artifacts/`: generated documentation and visualization outputs
