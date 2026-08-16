## @file
## Block-index regression test definition for stitched mesh output layouts.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

from pathlib import Path

import h5py
import numpy as np

from scripts.utils import regression_logging
from scripts.utils import streamline


RESULTS: list[tuple[str, bool]] = []
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    RESULTS.clear()
    streamline.clean_runtime_dirs()
    for scheme in ("row_major", "morton", "hilbert"):
        _configure(scheme)
        streamline.build()
        streamline.save_built_executable(_variant_name(scheme))


def _configure(scheme: str) -> None:
    streamline.apply_input_preset("uniform")
    streamline.set_setting("SIM_NX1", "192")
    streamline.set_setting("SIM_NX2", "128")
    streamline.set_setting("SIM_NX3", "1")
    streamline.set_setting("BLOCK_NX1", "64")
    streamline.set_setting("BLOCK_NX2", "64")
    streamline.set_setting("BLOCK_NX3", "1")
    streamline.set_setting("BLOCK_INDEX_SCHEME", scheme)


def _variant_name(scheme: str) -> str:
    return f"block_index_{scheme}"


def _gid_mapping(path: Path) -> list[tuple[tuple[int, int, int], int]]:
    with h5py.File(path, "r") as handle:
        mapping = [
            (
                (
                    int(group.attrs["logical_i"]),
                    int(group.attrs["logical_j"]),
                    int(group.attrs["logical_k"]),
                ),
                int(group.attrs["gid"]),
            )
            for group in handle["blocks"].values()
        ]
    return sorted(mapping)


def run() -> None:
    reference_data: np.ndarray | None = None
    reference_bounds: tuple[tuple[float, float, float], tuple[float, float, float]] | None = None
    row_major_mapping: list[tuple[tuple[int, int, int], int]] | None = None

    for scheme in ("row_major", "morton", "hilbert"):
        _configure(scheme)
        executable = streamline.variant_executable(_variant_name(scheme))

        self_test_output = streamline.run_binary("--self-test", executable=executable)
        self_test_passed = "self-test: PASS" in self_test_output

        output_prefix = streamline.output_prefix(f"block_index_{scheme}")
        streamline.run_binary(
            "--max-steps", "0", "--output-prefix", str(output_prefix),
            executable=executable,
        )
        output_path = streamline.output_path(output_prefix, 0)
        scheme_attr = streamline.h5_attribute(output_prefix, 0, "block_index_scheme")
        gid_mapping = _gid_mapping(output_path)
        gids = sorted(gid for _, gid in gid_mapping)
        compact_gids = gids == list(range(len(gid_mapping)))
        stitched, lower, upper = streamline.stitched_conserved(output_prefix, 0)

        same_state = True
        same_bounds = True
        mapping_changed = True
        if reference_data is None:
            reference_data = np.array(stitched, copy=True)
            reference_bounds = (lower, upper)
            row_major_mapping = gid_mapping
        else:
            assert reference_bounds is not None
            assert row_major_mapping is not None
            same_state = bool(np.allclose(stitched, reference_data))
            same_bounds = lower == reference_bounds[0] and upper == reference_bounds[1]
            if scheme != "row_major":
                mapping_changed = gid_mapping != row_major_mapping

        passed = (
            self_test_passed
            and scheme_attr == scheme
            and compact_gids
            and same_state
            and same_bounds
            and mapping_changed
        )
        RESULTS.append((scheme, passed))
        LOG.info(
            "block index scheme=%s self_test=%s scheme_attr=%s compact_gids=%s same_state=%s same_bounds=%s mapping_changed=%s",
            scheme,
            self_test_passed,
            scheme_attr,
            compact_gids,
            same_state,
            same_bounds,
            mapping_changed,
        )


def analyze() -> bool:
    return all(passed for _, passed in RESULTS)
## @endcond
