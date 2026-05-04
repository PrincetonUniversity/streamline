# Regression Testing

This directory mirrors the Athena++ regression-test layout:

- `run_tests.py`: top-level runner
- `scripts/tests/<suite>/<test>.py`: individual regression tests
- `scripts/utils/streamline.py`: shared build/run helpers

From the repository root, run:

```bash
python3 testsregression/run_tests.py
```

Or run selected suites / tests:

```bash
python3 testsregression/run_tests.py flux
python3 testsregression/run_tests.py pgen/presets
make regression
```

Each test module must define:

- `prepare()`
- `run()`
- `analyze()`

The runner restores the original `settings.mk` after each test and builds into
`testsregression/bin/` and `testsregression/obj/` so the main workspace build
artifacts are left untouched.
