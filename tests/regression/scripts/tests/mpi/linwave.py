## @file
## MPI linear-wave regression test definition and validation helpers.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False
LOG = regression_logging.get_logger(__name__)


def prepare() -> None:
    global PASSED
    PASSED = False
    streamline.clean_runtime_dirs()


def run() -> None:
    global PASSED
    streamline.apply_input_preset("linear_wave")
    streamline.set_setting("SIM_NX1", "128")
    streamline.set_setting("BLOCK_NX1", "32")
    streamline.build()

    serial_prefix = streamline.output_prefix("mpi_linwave_serial")
    streamline.run_binary(
        "--final-time",
        "0.1",
        "--x1-boundary",
        "periodic",
        "--output-prefix",
        str(serial_prefix),
    )

    mpi_prefix = streamline.output_prefix("mpi_linwave_mpi")
    streamline.run_mpi_binary(
        2,
        "--final-time",
        "0.1",
        "--x1-boundary",
        "periodic",
        "--output-prefix",
        str(mpi_prefix),
    )

    serial_conserved, _, _ = streamline.stitched_conserved(
        serial_prefix, streamline.latest_output_index(serial_prefix)
    )
    mpi_conserved, _, _ = streamline.stitched_conserved(
        mpi_prefix, streamline.latest_output_index(mpi_prefix)
    )
    difference = streamline.max_abs_diff(serial_conserved, mpi_conserved)
    LOG.info("max MPI/serial conserved difference=%0.3e", difference)
    PASSED = difference < 1.0e-11


def analyze() -> bool:
    return PASSED
## @endcond
