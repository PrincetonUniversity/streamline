## @file
## Exercise the pybind11 hydro extension through Python integration tests.

from __future__ import annotations

import importlib.util
import subprocess
import sys
import sysconfig
import unittest
from pathlib import Path


import numpy as np

## Repository root used to locate the build script and compiled extension.
REPO_ROOT = Path(__file__).resolve().parents[2]
## Helper script that builds the local pybind11 module on demand.
BUILD_SCRIPT = REPO_ROOT / "tools" / "build_pybind_module.py"
## Directory where the compiled extension is written.
BUILD_DIR = REPO_ROOT / "build" / "pybind11"
## Platform-specific extension suffix for Python extension modules.
EXT_SUFFIX = sysconfig.get_config_var("EXT_SUFFIX")


## Build or load the local pybind11 module and return the imported extension.
#  @return Imported `_streamline_hydro` extension module.
def load_extension():
    if not EXT_SUFFIX:
        raise RuntimeError("Python EXT_SUFFIX is not available")
    module_path = BUILD_DIR / f"_streamline_hydro{EXT_SUFFIX}"
    if not module_path.exists():
        subprocess.run([sys.executable, str(BUILD_SCRIPT)], cwd=REPO_ROOT, check=True)
        module_path = BUILD_DIR / f"_streamline_hydro{EXT_SUFFIX}"
    if not module_path.exists():
        raise FileNotFoundError("pybind11 module was not built")

    spec = importlib.util.spec_from_file_location("_streamline_hydro", str(module_path))
    if spec is None or spec.loader is None:
        raise ImportError(f"failed to load extension from {module_path}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

## Imported hydro helper extension under test.
hydro = load_extension()


## Integration tests for the pybind11 hydro helper module.
class StreamlineHydroBindingsTest(unittest.TestCase):
    ## Build a physically valid primitive state vector for the active dimensionality.
    #  @return Primitive state as a flat list ordered by `hydro.hydro_index`.
    def make_primitive_state(self) -> list[float]:
        state = [0.0] * hydro.nvar
        state[hydro.hydro_index["idn"]] = 1.0
        state[hydro.hydro_index["iv1"]] = 0.25
        if hydro.ndim >= 2:
            state[hydro.hydro_index["iv2"]] = -0.1
        if hydro.ndim >= 3:
            state[hydro.hydro_index["iv3"]] = 0.05
        state[hydro.hydro_index["ien"]] = 1.5
        return state

    ## Build a uniform primitive-state array over the configured mesh extents.
    #  @return Rank-4 NumPy array with the binding's native state layout.
    def make_state_array(self) -> np.ndarray:
        shape = (hydro.nvar, hydro.total_nx3, hydro.total_nx2, hydro.total_nx1)
        array = np.zeros(shape, dtype=np.float64)
        array[hydro.hydro_index["idn"], ...] = 1.0
        array[hydro.hydro_index["ien"], ...] = 1.0
        return array

    ## Verify module metadata mirrors the exported scalar helpers.
    #  @return `None`.
    def test_metadata_is_exposed(self) -> None:
        metadata = hydro.metadata()
        self.assertEqual(metadata["ndim"], hydro.ndim)
        self.assertEqual(metadata["nvar"], hydro.nvar)
        self.assertEqual(metadata["flux_name"], hydro.flux_name())

    ## Primitive and conserved conversions should be mutually consistent.
    #  @return `None`.
    def test_state_conversion_round_trip(self) -> None:
        primitive = self.make_primitive_state()
        conserved = hydro.primitive_to_conserved(primitive)
        recovered = hydro.conserved_to_primitive(conserved)
        np.testing.assert_allclose(recovered, primitive, rtol=0.0, atol=1.0e-9)

    ## Pressure reconstruction should recover the primitive pressure for a valid state.
    #  @return `None`.
    def test_pressure_from_conserved(self) -> None:
        primitive = self.make_primitive_state()
        conserved = hydro.primitive_to_conserved(primitive)
        self.assertAlmostEqual(
            hydro.pressure_from_conserved(conserved),
            primitive[hydro.hydro_index["ien"]],
            places=10,
        )

    ## Flux evaluation should produce a finite state-sized vector for valid inputs.
    #  @return `None`.
    def test_interface_flux_is_finite(self) -> None:
        left = self.make_primitive_state()
        right = self.make_primitive_state()
        flux = hydro.interface_flux(left, right, 0)
        self.assertEqual(len(flux), hydro.nvar)
        self.assertTrue(np.all(np.isfinite(np.asarray(flux, dtype=float))))

    ## Face reconstruction should leave a constant state unchanged on both sides.
    #  @return `None`.
    def test_reconstruct_face_preserves_constant_state(self) -> None:
        primitive = self.make_state_array()
        primitive[hydro.hydro_index["iv1"], ...] = 0.2
        left, right = hydro.reconstruct_face(
            primitive,
            0,
            hydro.nghost if hydro.ndim >= 3 else 0,
            hydro.nghost if hydro.ndim >= 2 else 0,
            hydro.nghost + 1,
        )
        np.testing.assert_allclose(left, right, rtol=0.0, atol=1.0e-12)

    ## The CFL timestep estimate should be strictly positive for a valid state.
    #  @return `None`.
    def test_estimate_dt_is_positive(self) -> None:
        conserved = self.make_state_array()
        dt = hydro.estimate_dt(conserved, [0.1, 0.1, 0.1])
        self.assertGreater(dt, 0.0)

    ## Conversion should reject states whose kinetic energy exceeds total energy.
    #  @return `None`.
    def test_conserved_to_primitive_rejects_negative_internal_energy(self) -> None:
        conserved = [0.0] * hydro.nvar
        conserved[hydro.hydro_index["idn"]] = 1.0
        conserved[hydro.hydro_index["iv1"]] = 2.0
        if hydro.ndim >= 2:
            conserved[hydro.hydro_index["iv2"]] = 1.0
        if hydro.ndim >= 3:
            conserved[hydro.hydro_index["iv3"]] = 1.0
        conserved[hydro.hydro_index["ien"]] = 0.1
        with self.assertRaises(RuntimeError):
            hydro.conserved_to_primitive(conserved)

    ## Flux evaluation should reject primitive states with nonphysical density.
    #  @return `None`.
    def test_interface_flux_rejects_zero_density(self) -> None:
        left = self.make_primitive_state()
        right = self.make_primitive_state()
        left[hydro.hydro_index["idn"]] = 0.0
        with self.assertRaises(RuntimeError):
            hydro.interface_flux(left, right, 0)

    ## Rank-4 array views should round-trip through the binding without data loss.
    #  @return `None`.
    def test_array_round_trip(self) -> None:
        array = np.arange(
            hydro.nvar * hydro.total_nx3 * hydro.total_nx2 * hydro.total_nx1,
            dtype=np.float64,
        ).reshape((hydro.nvar, hydro.total_nx3, hydro.total_nx2, hydro.total_nx1))
        array_view = hydro.numpy_to_array_view_4(array)
        self.assertEqual(
            array_view.shape,
            (hydro.nvar, hydro.total_nx3, hydro.total_nx2, hydro.total_nx1),
        )
        copy_a = hydro.state_array_to_numpy(array_view)
        copy_b = hydro.array_view_to_numpy_copy(array_view)
        np.testing.assert_array_equal(copy_a, array)
        np.testing.assert_array_equal(copy_b, array)

    ## Rank-4 conversion should also work for non-simulation-shaped arrays.
    #  @return `None`.
    def test_arbitrary_rank4_extents_round_trip(self) -> None:
        array = np.arange(2 * 3 * 4 * 5, dtype=np.float64).reshape((2, 3, 4, 5))
        array_view = hydro.numpy_to_array_view_4(array)
        copy = array_view.to_numpy()
        self.assertEqual(array_view.shape, (2, 3, 4, 5))
        np.testing.assert_array_equal(copy, array)

    ## Conversion should reject non-contiguous NumPy inputs.
    #  @return `None`.
    def test_array_validation_rejects_non_contiguous(self) -> None:
        array = self.make_state_array()[..., ::-1]
        with self.assertRaises(ValueError):
            hydro.numpy_to_array_view_4(array)

    ## Conversion should reject arrays that do not have rank 4.
    #  @return `None`.
    def test_array_validation_rejects_wrong_rank(self) -> None:
        with self.assertRaises(ValueError):
            hydro.numpy_to_array_view_4(np.zeros((hydro.nvar, hydro.total_nx1), dtype=np.float64))


if __name__ == "__main__":
    unittest.main()
