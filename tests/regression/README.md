# Regression Testing

This directory mirrors the Athena++ regression-test layout:

- `run_tests.py`: top-level runner
- `scripts/tests/<suite>/<test>.py`: individual regression tests
- `scripts/utils/streamline.py`: shared build/run helpers
- `scripts/coverage_manifest.py`: source-to-preset coverage inventory

From the repository root, run:

```bash
python tests/regression/run_tests.py
```

Or run selected suites / tests:

```bash
python tests/regression/run_tests.py hydro
python tests/regression/run_tests.py hydro/sod
python tests/regression/run_tests.py pgen/presets
python tests/regression/run_tests.py --coverage hydro/sod
python tests/regression/run_tests.py --log-level stream mpi/linwave
make regression
make regression-metadata
make regression REGRESSION_ARGS=--coverage
make harness-test
make vis-test
```

`make regression-metadata` runs the fast metadata-only guardrail. It audits
problem-generator registration, input-preset coverage, and visual-preset
coverage without compiling, running, or rendering a simulation. The older
`make regression-fast` name remains as an alias.

Runner usage:

```bash
python tests/regression/run_tests.py [--coverage] [--log-level LEVEL] [suite ...] [suite/test ...]
```

Accepted `--log-level` values match `tests/regression/scripts/utils/regression_logging.py`:

- `debug`: everything, including runner progress, build output, and solver output
- `stream`: solver output plus `make` output
- `info`: runner progress messages plus `stream` and `make` output
- `make`: build output and warnings/errors; default
- `warning`, `error`, `critical`: progressively quieter thresholds

The runner logs build commands and `make` output through a custom `MAKE` level,
and solver stdout/stderr through a custom `STREAM` level. Because the default
threshold is `make`, a plain run shows compilation output and failures without
the extra per-test progress chatter. Use `--log-level info` or `--log-level debug`
when you want the runner's discovery/selection messages as well.

Use `--coverage` when you want regression builds instrumented with compiler
coverage flags. The flag applies only to the regression-only build under
`tests/regression/bin/` and `tests/regression/obj/`, writes a coverage summary to
`artifacts/coverage/regression/summary.md`, accumulates line coverage across all
selected regression tests in that run, and `make regression` can forward it with
`REGRESSION_ARGS=--coverage`.

The CI regression matrix runs the complete suite with `--coverage` and uploads
one coverage report artifact per compiler and operating system.

Each test module must define:

- `prepare()`
- `run()`
- `analyze()`

The coverage manifest classifies each problem generator as compile/self-test,
evolved numerical, and visual coverage. The `pgen/coverage_manifest` test
compares it with the actual `src/pgen/*.cpp` inventory and input presets, so a
new generator or preset cannot be silently omitted. The `pgen/presets` test
independently builds every registered preset, evolves its saved executable for
exactly 10 steps, and verifies the completed step, runtime problem identifier,
HDF5 contract, finite state, and positive density. Visual artifacts supplement
the numerical analyzers; they are not substitutes for them.

The runner restores the original `settings.mk` after each test and builds into
`tests/regression/bin/` and `tests/regression/obj/` so the main workspace build
artifacts are left untouched.

The visual suite writes final PNG artifacts for the core problem generators under
`artifacts/vis/`. Each rendered case also checks that its HDF5 problem metadata
matches the requested preset and that density is finite. The spherical blast
additionally requires a final density span of at least `1.0`, which guards
against an inert pressure region or a visually plausible but uniform image.

In a combined run, visual tests execute after the numerical and structural suites
and are skipped if an earlier test failed. A standalone `vis` selection remains
available for plot development, but its artifacts do not replace the numerical
acceptance checks.

## Numerical thresholds

Thresholds live as named constants beside each analyzer. They are streamline
baselines rather than values copied from Athena++:

- Linear-wave HLLC and LLF errors are measured at 32, 64, 128, and 256 zones.
  Errors must decrease at every refinement, and the order fitted across all four
  resolutions must be at least 1.9 for density, velocity, and pressure.
  Adjacent-pair orders are also logged for diagnosis. The finest-grid ceilings
  are `2.0e-5`, `2.0e-5`, and `2.5e-5`; the current macOS/Apple-Clang fitted
  orders range from 1.99 to 2.04.
- Sod HLLC and LLF errors must improve by at least 1.05x from 128 to 256 zones,
  with fine-grid ceilings of `0.04`, `0.05`, and `0.05` for density, velocity,
  and pressure. Directional 128-zone errors must agree within `5e-5`.
- Carbuncle checks require finite conserved fields and positive pressure. The
  HLLC/LLF planarity limits are `1e-10`/`1e-8`, density-spread limits are
  `1e-11`/`1e-8`, and transverse velocity growth must remain below `0.03`.
- The spherical blast conserves mass and energy, remains symmetric to `1e-10`,
  and tracks the 2D Sedov-Taylor radius law, `R proportional to t^(1/2)`, to 8%.
  Its 64- and 128-zone shock radii must agree within `0.02` domain lengths.
- The Woodward-Colella interacting blast conserves mass and energy and compares
  a 256-zone result with a volume-averaged 512-zone reference. Relative L1
  limits are `0.10`, `0.15`, and `0.08` for density, momentum, and energy, and
  the density-peak positions must agree within `0.03` domain lengths.
- Kelvin-Helmholtz HLLC and LLF runs require at least 3x transverse kinetic
  energy growth, a mixed-cell fraction of at least `0.02`, positive density and
  pressure, and conserved-mean drift no larger than `2e-10`.
- Uniform HLLC and LLF states are evolved for two domain sound-crossing times at
  both zero velocity and `1e-3` times the sound speed. State and conserved-sum
  drift must remain below `2e-13`.
- Row-major, Morton, and Hilbert block indexing are checked in 2D and 3D against
  independent exact coordinate-to-gid tables, in addition to the C++ self-test.
- Serial and one-rank MPI fields must be bitwise identical. Two- and four-rank
  evolved fields use a full-field maximum absolute tolerance of `1e-11` and
  must have identical stitched bounds and block metadata.

These limits leave margin above the recorded baseline while remaining tight
enough to catch loss of convergence, directional asymmetry, or decomposition
dependence. Recalibrate them only with a documented convergence or
cross-compiler study.

`make harness-test` exercises runner selection and lifecycle behavior, manifest
alias/audit behavior, settings overlays, primitive conversion, and representative
valid and corrupt HDF5 contracts. The `pgen/cli` regression separately checks a
valid invocation plus unknown, missing, malformed, and invalid-boundary options.

## Runtime and build-mode policy

The solver's `elapsed-s` value measures active evolution only: it accumulates
the time spent in `Advance()` calls after initialization and before output
writing. The runner logs `active runtime` for each test and a final
`regression performance` line with the sum of `active-rank-minutes`, computed
as active solver seconds times MPI ranks divided by 60. Compilation,
initialization, output, and Python-side analysis are excluded from this
summary. The runner also logs `runtime test=<id> seconds=<value>` for every
attempted test; that whole-test timing remains available for diagnostics.
CI passes `--performance-metrics-path` to write the same aggregate as a
`regression_suite` archive record.
Modules with `EXPENSIVE = True` are labeled in the start log; the visual suite is
currently the explicitly expensive case and remains part of the default suite.

`STREAM_GPU=1` has compile-only coverage through `pgen/build_modes` and
`make regression-gpu-build`. GPU execution is not a current CI promise because
the compiler matrix has no GPU runner. CPU regressions run under GCC, Clang,
Intel oneAPI, and Apple Clang jobs in `.github/workflows/ci.yml`.

The MPI regression may report a skip on restricted local hosts that prohibit
the launcher from opening transport sockets. CI sets `STREAMLINE_REQUIRE_MPI=1`
for the Ubuntu GCC job, converting that same condition into a failure so MPI
coverage cannot silently disappear from every job.
