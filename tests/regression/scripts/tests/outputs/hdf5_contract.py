"""HDF5 schema, block metadata, and stitched-state regression checks."""

## @file
## HDF5 schema, block metadata, and stitched-state regression checks.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import shutil

import h5py

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()
    for scheme in ("row_major", "morton", "hilbert"):
        _configure(scheme)
        streamline.build()
        streamline.save_built_executable(_variant_name(scheme))


def _configure(scheme: str) -> None:
    streamline.apply_input_preset("uniform")
    streamline.set_setting("STREAM_DIM", "2")
    streamline.set_setting("SIM_NX1", "128")
    streamline.set_setting("SIM_NX2", "96")
    streamline.set_setting("SIM_NX3", "1")
    streamline.set_setting("BLOCK_NX1", "32")
    streamline.set_setting("BLOCK_NX2", "32")
    streamline.set_setting("BLOCK_NX3", "1")
    streamline.set_setting("BLOCK_INDEX_SCHEME", scheme)


def _variant_name(scheme: str) -> str:
    return f"hdf5_contract_{scheme}"


def run() -> None:
    global PASSED
    reference = None
    PASSED = True
    for scheme in ("row_major", "morton", "hilbert"):
        _configure(scheme)
        executable = streamline.variant_executable(_variant_name(scheme))
        prefix = streamline.output_prefix(f"hdf5_contract_{scheme}")
        streamline.run_binary(
            "--max-steps", "0", "--output-prefix", str(prefix),
            executable=executable,
        )
        index = streamline.latest_output_index(prefix)
        path = streamline.output_path(prefix, index)
        contract = streamline.validate_hdf5_contract(path)
        state, lower, upper = streamline.stitched_conserved(prefix, index)
        if reference is None:
            reference = (state, lower, upper)
        else:
            ref_state, ref_lower, ref_upper = reference
            PASSED = PASSED and streamline.max_abs_diff(state, ref_state) == 0.0
            PASSED = PASSED and lower == ref_lower and upper == ref_upper
        LOG.info("HDF5 scheme=%s contract=%s bounds=%s..%s", scheme, contract, lower, upper)

        corrupted = streamline.TMP_DIR / f"hdf5_contract_{scheme}_corrupt.h5"
        shutil.copy2(path, corrupted)
        with h5py.File(corrupted, "r+") as handle:
            del handle["blocks"][next(iter(handle["blocks"]))].attrs["gid"]
        try:
            streamline.validate_hdf5_contract(corrupted)
        except ValueError as error:
            LOG.info("corrupt HDF5 fixture rejected clearly: %s", error)
        else:
            PASSED = False
            LOG.error("corrupt HDF5 fixture was accepted: %s", corrupted)


def analyze() -> bool:
    return PASSED

## @endcond
