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
make regression REGRESSION_ARGS=--coverage
make vis-test
```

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

Each test module must define:

- `prepare()`
- `run()`
- `analyze()`

The coverage manifest classifies each problem generator as compile/self-test,
evolved numerical, and visual coverage. The `pgen/coverage_manifest` test
compares it with the actual `src/pgen/*.cpp` inventory and input presets, so a
new generator cannot be silently omitted. Visual artifacts supplement the
numerical analyzers; they are not substitutes for them.

The runner restores the original `settings.mk` after each test and builds into
`tests/regression/bin/` and `tests/regression/obj/` so the main workspace build
artifacts are left untouched.

The visual suite writes final PNG artifacts for the core problem generators under
`artifacts/vis/`.
