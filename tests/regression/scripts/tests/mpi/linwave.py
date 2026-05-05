from __future__ import annotations

from scripts.utils import streamline


PASSED = False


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
    PASSED = streamline.max_abs_diff(serial_conserved, mpi_conserved) < 1.0e-11


def analyze() -> bool:
    return PASSED
