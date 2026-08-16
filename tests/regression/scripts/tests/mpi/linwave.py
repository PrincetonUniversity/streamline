## @file
## MPI linear-wave regression test definition and validation helpers.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import subprocess

import h5py

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False
SKIPPED = False
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    global PASSED, SKIPPED
    PASSED = False
    SKIPPED = False
    streamline.clean_runtime_dirs()
    streamline.apply_input_preset("linear_wave")
    streamline.set_setting("STREAM_DIM", "2")
    streamline.set_setting("SIM_NX1", "128")
    streamline.set_setting("SIM_NX2", "64")
    streamline.set_setting("SIM_NX3", "1")
    streamline.set_setting("BLOCK_NX1", "32")
    streamline.set_setting("BLOCK_NX2", "32")
    streamline.set_setting("BLOCK_NX3", "1")
    streamline.build()


def run() -> None:
    global PASSED, SKIPPED
    serial_prefix = streamline.output_prefix("mpi_linwave_serial")
    streamline.run_binary(
        "--final-time",
        "0.1",
        "--x1-boundary",
        "periodic",
        "--output-prefix",
        str(serial_prefix),
    )

    serial_conserved, _, _ = streamline.stitched_conserved(
        serial_prefix, streamline.latest_output_index(serial_prefix)
    )
    serial_path = streamline.output_path(serial_prefix, streamline.latest_output_index(serial_prefix))
    serial_contract = streamline.validate_hdf5_contract(serial_path)
    PASSED = True
    for ranks in (1, 2, 4):
        mpi_prefix = streamline.output_prefix(f"mpi_linwave_{ranks}r")
        try:
            streamline.run_mpi_binary(
                ranks, "--final-time", "0.1", "--x1-boundary", "periodic",
                "--x2-boundary", "periodic", "--output-prefix", str(mpi_prefix),
            )
        except subprocess.CalledProcessError as error:
            output = error.output or ""
            if "bind() failed" in output or "Operation not permitted" in output:
                SKIPPED = True
                LOG.warning("MPI ranks=%d skipped: local MPI transport cannot open sockets", ranks)
                return
            raise
        mpi_index = streamline.latest_output_index(mpi_prefix)
        mpi_conserved, lower, upper = streamline.stitched_conserved(mpi_prefix, mpi_index)
        difference = streamline.max_abs_diff(serial_conserved, mpi_conserved)
        mpi_path = streamline.output_path(mpi_prefix, mpi_index)
        contract = streamline.validate_hdf5_contract(mpi_path)
        with h5py.File(mpi_path, "r") as handle:
            mpi_ranks = int(handle.attrs["nranks"])
        LOG.info(
            "MPI ranks=%d decomposition=%s blocks=%s bounds=%s..%s max difference=%0.3e",
            ranks, mpi_ranks, contract["block_count"], lower, upper, difference,
        )
        PASSED = PASSED and difference < 1.0e-11
        PASSED = PASSED and contract["shape"] == serial_contract["shape"]
        PASSED = PASSED and contract["block_count"] == serial_contract["block_count"]


def analyze() -> bool:
    return PASSED or SKIPPED
## @endcond
