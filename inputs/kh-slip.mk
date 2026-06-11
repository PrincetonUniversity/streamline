# Settings for streamline parameters
#
# Athena++ analog: inputs/hydro/athinput.kh-slip
PROBLEM_FILE = kelvin_helmholtz.cpp
FLUX_SOLVER = hllc
EXTRA_DEFS += -DGAMMA=1.4

STREAM_DIM = 2
STREAM_GPU = 0

X1MIN = -1.0
X1MAX = 1.0
X2MIN = -0.5
X2MAX = 0.5
TEND = 5.0
IX1_BC = periodic
OX1_BC = periodic
IX2_BC = periodic
OX2_BC = periodic

SIM_NX1 = 256
SIM_NX2 = 128
SIM_NX3 = 1

BLOCK_NX1 = 64
BLOCK_NX2 = 64
BLOCK_NX3 = 1
BLOCK_INDEX_SCHEME = row_major
