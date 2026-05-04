# Regression Testing

This directory mirrors the Athena++ regression-test layout:

- `run_tests.py`: top-level runner
- `scripts/tests/<suite>/<test>.py`: individual regression tests
- `scripts/utils/streamline.py`: shared build/run helpers

From the repository root, run:

```bash
python3 tests/regression/run_tests.py
```

Or run selected suites / tests:

```bash
python3 tests/regression/run_tests.py hydro
python3 tests/regression/run_tests.py pgen/presets
make regression
```

Each test module must define:

- `prepare()`
- `run()`
- `analyze()`

The runner restores the original `settings.mk` after each test and builds into
`tests/regression/bin/` and `tests/regression/obj/` so the main workspace build
artifacts are left untouched.
