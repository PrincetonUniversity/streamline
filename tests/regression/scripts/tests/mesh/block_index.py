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
SCHEMES = ("row_major", "morton", "hilbert")
DIMENSIONS = (2, 3)
EXPECTED_ORDER = {
    (2, "row_major"): (
        (0, 0, 0), (1, 0, 0), (2, 0, 0),
        (0, 1, 0), (1, 1, 0), (2, 1, 0),
    ),
    (2, "morton"): (
        (0, 0, 0), (1, 0, 0), (0, 1, 0),
        (1, 1, 0), (2, 0, 0), (2, 1, 0),
    ),
    (2, "hilbert"): (
        (0, 0, 0), (1, 0, 0), (1, 1, 0),
        (0, 1, 0), (2, 1, 0), (2, 0, 0),
    ),
    (3, "row_major"): (
        (0, 0, 0), (1, 0, 0), (2, 0, 0), (0, 1, 0),
        (1, 1, 0), (2, 1, 0), (0, 0, 1), (1, 0, 1),
        (2, 0, 1), (0, 1, 1), (1, 1, 1), (2, 1, 1),
    ),
    (3, "morton"): (
        (0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 0),
        (0, 0, 1), (1, 0, 1), (0, 1, 1), (1, 1, 1),
        (2, 0, 0), (2, 1, 0), (2, 0, 1), (2, 1, 1),
    ),
    (3, "hilbert"): (
        (0, 0, 0), (0, 1, 0), (1, 1, 0), (1, 0, 0),
        (1, 0, 1), (1, 1, 1), (0, 1, 1), (0, 0, 1),
        (2, 1, 1), (2, 0, 1), (2, 0, 0), (2, 1, 0),
    ),
}


def prepare() -> None:
    RESULTS.clear()
    streamline.clean_runtime_dirs()
    for dimension in DIMENSIONS:
        for scheme in SCHEMES:
            _configure(dimension, scheme)
            streamline.build()
            streamline.save_built_executable(_variant_name(dimension, scheme))


def _configure(dimension: int, scheme: str) -> None:
    streamline.apply_input_preset("uniform")
    streamline.set_setting("STREAM_DIM", str(dimension))
    streamline.set_setting("SIM_NX1", "12")
    streamline.set_setting("SIM_NX2", "8")
    streamline.set_setting("SIM_NX3", "8" if dimension == 3 else "1")
    streamline.set_setting("BLOCK_NX1", "4")
    streamline.set_setting("BLOCK_NX2", "4")
    streamline.set_setting("BLOCK_NX3", "4" if dimension == 3 else "1")
    streamline.set_setting("BLOCK_INDEX_SCHEME", scheme)


def _variant_name(dimension: int, scheme: str) -> str:
    return f"block_index_{dimension}d_{scheme}"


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
    reference_data: dict[int, np.ndarray] = {}
    reference_bounds: dict[
        int, tuple[tuple[float, float, float], tuple[float, float, float]]
    ] = {}

    for dimension in DIMENSIONS:
        for scheme in SCHEMES:
            _configure(dimension, scheme)
            executable = streamline.variant_executable(_variant_name(dimension, scheme))

            self_test_output = streamline.run_binary("--self-test", executable=executable)
            self_test_passed = "self-test: PASS" in self_test_output

            output_prefix = streamline.output_prefix(f"block_index_{dimension}d_{scheme}")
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
            expected_mapping = sorted(
                (logical, gid)
                for gid, logical in enumerate(EXPECTED_ORDER[(dimension, scheme)])
            )
            mapping_matches = gid_mapping == expected_mapping
            if dimension not in reference_data:
                reference_data[dimension] = np.array(stitched, copy=True)
                reference_bounds[dimension] = (lower, upper)
            else:
                same_state = bool(np.array_equal(stitched, reference_data[dimension]))
                same_bounds = (
                    lower == reference_bounds[dimension][0]
                    and upper == reference_bounds[dimension][1]
                )

            passed = (
                self_test_passed
                and scheme_attr == scheme
                and compact_gids
                and same_state
                and same_bounds
                and mapping_matches
            )
            RESULTS.append((f"{dimension}d/{scheme}", passed))
            LOG.info(
                "block index dimension=%d scheme=%s self_test=%s scheme_attr=%s "
                "compact_gids=%s same_state=%s same_bounds=%s mapping_matches=%s",
                dimension,
                scheme,
                self_test_passed,
                scheme_attr,
                compact_gids,
                same_state,
                same_bounds,
                mapping_matches,
            )


def analyze() -> bool:
    return all(passed for _, passed in RESULTS)
## @endcond
