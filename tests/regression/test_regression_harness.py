"""Unit tests for regression discovery, manifests, settings, and data helpers."""

## @file
## Unit tests for regression discovery, manifests, settings, and data helpers.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import json
import logging
import sys
import tempfile
import types
import unittest
from pathlib import Path

import h5py
import numpy as np


REGRESSION_ROOT = Path(__file__).resolve().parent
if str(REGRESSION_ROOT) not in sys.path:
    sys.path.insert(0, str(REGRESSION_ROOT))

import run_tests  # noqa: E402
from scripts import coverage_manifest  # noqa: E402
from scripts.utils import streamline  # noqa: E402


class RegressionHarnessTest(unittest.TestCase):
    """Verify pure regression-runner and manifest behavior."""

    def test_select_tests_supports_suites_exact_ids_and_deduplication(self) -> None:
        available = {
            "hydro/alpha": "tests.alpha",
            "hydro/beta": "tests.beta",
            "mesh/gamma": "tests.gamma",
        }
        self.assertEqual(
            run_tests.select_tests(available, ["hydro", "hydro/alpha"]),
            [("hydro/alpha", "tests.alpha"), ("hydro/beta", "tests.beta")],
        )
        with self.assertRaisesRegex(KeyError, "unknown test or suite"):
            run_tests.select_tests(available, ["missing"])

    def test_runtime_metric_reports_rank_minutes(self) -> None:
        metric = streamline.RuntimeMetric(seconds=30.0, ranks=4)
        self.assertAlmostEqual(metric.rank_minutes, 2.0)

    def test_write_performance_metrics_creates_archive_record(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "nested" / "regression.json"
            run_tests.write_performance_metrics(
                path,
                active_simulations=3,
                active_solver_seconds=12.5,
                active_rank_minutes=1.25,
            )
            self.assertEqual(
                json.loads(path.read_text(encoding="utf-8")),
                {
                    "active_rank_minutes": 1.25,
                    "active_simulations": 3,
                    "active_solver_seconds": 12.5,
                    "benchmark": "regression_suite",
                },
            )

    def test_run_test_executes_lifecycle_and_reports_module_skip(self) -> None:
        module_name = "regression_harness_fake_module"
        module = types.ModuleType(module_name)
        calls: list[str] = []
        module.prepare = lambda: calls.append("prepare")
        module.run = lambda: calls.append("run")
        module.analyze = lambda: calls.append("analyze") or True
        module.SKIPPED = True
        sys.modules[module_name] = module
        try:
            passed, skipped = run_tests.run_test(
                "harness/fake",
                module_name,
                logging.getLogger("harness.fake"),
            )
        finally:
            del sys.modules[module_name]
        self.assertEqual(calls, ["prepare", "run", "analyze"])
        self.assertTrue(passed)
        self.assertTrue(skipped)

    def test_manifest_audit_rejects_unregistered_input_presets(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "src" / "pgen").mkdir(parents=True)
            (root / "inputs").mkdir()
            for source in coverage_manifest.manifest_inventory():
                (root / "src" / "pgen" / source).touch()
            for preset in coverage_manifest.preset_inventory():
                (root / "inputs" / f"{preset}.mk").touch()
            self.assertEqual(coverage_manifest.audit(root), [])

            (root / "inputs" / "orphan.mk").touch()
            self.assertIn(
                "input presets missing from manifest: orphan",
                coverage_manifest.audit(root),
            )

    def test_manifest_problem_names_follow_source_not_alias(self) -> None:
        self.assertEqual(
            coverage_manifest.expected_problem_name("kh-shear"),
            "kelvin_helmholtz",
        )
        self.assertEqual(coverage_manifest.expected_problem_name("sedov_full"), "sedov")
        with self.assertRaisesRegex(KeyError, "unregistered input preset"):
            coverage_manifest.expected_problem_name("missing")

    def test_setting_overlay_updates_and_inserts_without_duplication(self) -> None:
        original = "# settings\n\nSTREAM_DIM = 2\n"
        updated = streamline.overlay_settings(
            original, {"STREAM_DIM": "3", "EXTRA_DEFS": "-DTEST=1"}
        )
        self.assertEqual(updated.count("STREAM_DIM"), 1)
        self.assertEqual(updated.count("EXTRA_DEFS"), 1)
        self.assertIn("STREAM_DIM = 3", updated)
        self.assertIn("EXTRA_DEFS = -DTEST=1", updated)

    def test_primitive_fields_include_all_velocity_components(self) -> None:
        conserved = np.zeros((4, 1, 1, 1), dtype=float)
        conserved[0] = 2.0
        conserved[1] = 2.0
        conserved[2] = 4.0
        conserved[3] = 10.0
        density, velocities, pressure = streamline.primitive_fields(conserved)
        np.testing.assert_array_equal(density, 2.0)
        np.testing.assert_array_equal(velocities[:, 0, 0, 0], (1.0, 2.0))
        self.assertAlmostEqual(float(pressure[0, 0, 0]), 10.0 / 3.0)


class Hdf5ContractTest(unittest.TestCase):
    """Verify representative HDF5 contract rejection paths."""

    @staticmethod
    def _write_valid(path: Path) -> None:
        with h5py.File(path, "w") as handle:
            handle.attrs.update(
                stream_dim=2,
                nvar=4,
                step=0,
                time=0.0,
                nranks=1,
                problem="uniform",
                flux="hllc",
                block_index_scheme="row_major",
            )
            blocks = handle.create_group("blocks")
            block = blocks.create_group("block_0000")
            block.attrs.update(
                gid=0,
                logical_i=0,
                logical_j=0,
                logical_k=0,
                x1min=0.0,
                x1max=1.0,
                x2min=0.0,
                x2max=1.0,
                x3min=0.0,
                x3max=1.0,
            )
            block.create_dataset("conserved", data=np.ones((4, 1, 2, 2)))

    def test_valid_contract_is_accepted(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "valid.h5"
            self._write_valid(path)
            contract = streamline.validate_hdf5_contract(path)
            self.assertEqual(contract["block_count"], 1)
            self.assertEqual(contract["shape"], (4, 1, 2, 2))

    def test_missing_root_metadata_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "missing-root.h5"
            self._write_valid(path)
            with h5py.File(path, "r+") as handle:
                del handle.attrs["problem"]
            with self.assertRaisesRegex(ValueError, "missing root HDF5 attributes: problem"):
                streamline.validate_hdf5_contract(path)

    def test_nonfloating_conserved_dataset_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "integer-data.h5"
            self._write_valid(path)
            with h5py.File(path, "r+") as handle:
                block = handle["blocks"]["block_0000"]
                del block["conserved"]
                block.create_dataset("conserved", data=np.ones((4, 1, 2, 2), dtype=int))
            with self.assertRaisesRegex(ValueError, "incompatible type/shape"):
                streamline.validate_hdf5_contract(path)


if __name__ == "__main__":
    unittest.main()

## @endcond
