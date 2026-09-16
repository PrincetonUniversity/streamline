# Python Bindings

The repository now includes a local pybind11 extension for fast hydro unit tests without
running the full binary or MPI path.

## Scope

The phase-1 module is hydro-focused:

- `primitive_to_conserved`
- `conserved_to_primitive`
- `pressure_from_conserved`
- `flux_name`
- `interface_flux`
- `reconstruct_face`
- `estimate_dt`

It also supports round-tripping C-contiguous `numpy.float64` arrays shaped
`(n, k, j, i)` through the existing rank-4 `ArrayView` / `StreamArray` layout.
The explicit conversion helpers accept arbitrary rank-4 extents; hydro routines such
as `reconstruct_face` and `estimate_dt` still require solver-sized arrays.

## Array Conversion

- `numpy_to_array_view_4(array)` validates a rank-4 C-contiguous `float64` array and
  returns an `ArrayView4` wrapper.
- `ArrayView4.to_numpy()` copies the wrapped view back to NumPy.
- `array_view_to_numpy_copy(...)` and `state_array_to_numpy(...)` accept either a
  raw NumPy array or an `ArrayView4` wrapper.

## Dependencies

Install these into the Python environment you want to use for bindings work:

- `pybind11`
- `numpy`

The tests use the standard library `unittest` runner, so `pytest` is optional.

## Build

```bash
python tools/build_pybind_module.py
```

The compiled extension is written to `build/pybind11/`.

The build script reads the local `settings.mk` when present and otherwise uses the
public `inputs/sod.mk` configuration for `STREAM_DIM`, `FLUX_SOLVER`, and block/grid
sizes so the Python module matches the active solver setup.

## Test

```bash
python -m unittest tests.python.test_streamline_hydro
```

The test module will try to build the extension automatically if it is missing.
