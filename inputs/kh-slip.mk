# Settings for streamline parameters
#
# Athena++ analog: inputs/hydro/athinput.kh-slip
# Runtime flags still needed for a closer match:
#   --x1-boundary periodic --x2-boundary periodic
# Domain extents are runtime-configured in streamline, not in this preset.

PROBLEM_FILE = kelvin_helmholtz.cpp
FLUX_SOLVER = hllc
EXTRA_DEFS += -DGAMMA=1.4

STREAM_DIM = 2
STREAM_GPU = 0

SIM_NX1 = 256
SIM_NX2 = 128
SIM_NX3 = 1

BLOCK_NX1 = 64
BLOCK_NX2 = 64
BLOCK_NX3 = 1
