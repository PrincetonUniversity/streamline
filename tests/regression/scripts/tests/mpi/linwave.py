## @file
## MPI linear-wave regression test definition and validation helpers.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import os
import subprocess

import h5py

from scripts.utils import regression_logging
from scripts.utils import streamline


PASSED = False
SKIPPED = False
REQUIRE_MPI = os.environ.get("STREAMLINE_REQUIRE_MPI", "0") == "1"
RANK_COUNTS = (1, 2, 4)
FULL_FIELD_TOLERANCE = 1.0e-11
STAGES = (
    ("initial", ("--max-steps", "0")),
    ("evolved", ("--final-time", "0.1")),
)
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
    references: dict[str, tuple[object, ...]] = {}
    boundary_args = ("--x1-boundary", "periodic", "--x2-boundary", "periodic")
    for stage, stage_args in STAGES:
        serial_prefix = streamline.output_prefix(f"mpi_linwave_serial_{stage}")
        streamline.run_binary(
            *stage_args, *boundary_args, "--output-prefix", str(serial_prefix)
        )
        serial_index = streamline.latest_output_index(serial_prefix)
        serial_conserved, serial_lower, serial_upper = streamline.stitched_conserved(
            serial_prefix, serial_index
        )
        serial_path = streamline.output_path(serial_prefix, serial_index)
        serial_contract = streamline.validate_hdf5_contract(serial_path)
        references[stage] = (
            serial_conserved, serial_lower, serial_upper, serial_contract
        )

    PASSED = True
    for ranks in RANK_COUNTS:
        for stage, stage_args in STAGES:
            mpi_prefix = streamline.output_prefix(f"mpi_linwave_{ranks}r_{stage}")
            try:
                streamline.run_mpi_binary(
                    ranks, *stage_args, *boundary_args,
                    "--output-prefix", str(mpi_prefix),
                )
            except subprocess.CalledProcessError as error:
                output = error.output or ""
                if "bind() failed" in output or "Operation not permitted" in output:
                    if REQUIRE_MPI:
                        LOG.error(
                            "MPI ranks=%d stage=%s is required but transport failed",
                            ranks,
                            stage,
                        )
                        PASSED = False
                        return
                    SKIPPED = True
                    LOG.warning(
                        "MPI ranks=%d stage=%s skipped: local MPI transport cannot open sockets",
                        ranks, stage,
                    )
                    return
                raise

            serial_conserved, serial_lower, serial_upper, serial_contract = references[stage]
            mpi_index = streamline.latest_output_index(mpi_prefix)
            mpi_conserved, lower, upper = streamline.stitched_conserved(mpi_prefix, mpi_index)
            report = streamline.max_abs_diff_report(serial_conserved, mpi_conserved)
            mpi_path = streamline.output_path(mpi_prefix, mpi_index)
            contract = streamline.validate_hdf5_contract(mpi_path)
            with h5py.File(mpi_path, "r") as handle:
                mpi_ranks = int(handle.attrs["nranks"])
            ownership = tuple(
                sum(1 for gid in contract["gids"] if gid % ranks == rank)
                for rank in range(ranks)
            )
            location = report.location
            LOG.info(
                "MPI ranks=%d stage=%s decomposition=%s ownership=%s bounds=%s..%s "
                "max_difference=%0.3e variable=%d cell=(k=%d,j=%d,i=%d)",
                ranks, stage, contract["block_counts"], ownership, lower, upper,
                report.max_abs, location[0], location[1], location[2], location[3],
            )
            tolerance = 0.0 if ranks == 1 else FULL_FIELD_TOLERANCE
            metadata_matches = (
                contract["shape"] == serial_contract["shape"]
                and contract["block_count"] == serial_contract["block_count"]
                and contract["gids"] == serial_contract["gids"]
                and contract["logicals"] == serial_contract["logicals"]
                and contract["block_bounds"] == serial_contract["block_bounds"]
                and lower == serial_lower
                and upper == serial_upper
                and mpi_ranks == ranks
            )
            case_passed = report.max_abs <= tolerance and metadata_matches
            if not case_passed:
                LOG.error(
                    "MPI comparison failed ranks=%d stage=%s tolerance=%0.3e "
                    "max_difference=%0.3e variable=%d cell=(k=%d,j=%d,i=%d) metadata_matches=%s",
                    ranks, stage, tolerance, report.max_abs,
                    location[0], location[1], location[2], location[3], metadata_matches,
                )
            PASSED = PASSED and case_passed


def analyze() -> bool:
    return PASSED or (SKIPPED and not REQUIRE_MPI)
## @endcond
