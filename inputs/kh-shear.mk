# Settings for streamline parameters
#
# Athena++ analog: inputs/hydro/athinput.kh-shear
PROBLEM_FILE = kelvin_helmholtz.cpp
FLUX_SOLVER = hllc
EXTRA_DEFS += -DGAMMA=1.6666667

STREAM_DIM = 2
STREAM_GPU = 0

X1MIN = -0.5
X1MAX = 0.5
X2MIN = -0.5
X2MAX = 0.5
TEND = 5.0
IX1_BC = periodic
OX1_BC = periodic
IX2_BC = reflecting
OX2_BC = reflecting

SIM_NX1 = 256
SIM_NX2 = 256
SIM_NX3 = 1

BLOCK_NX1 = 64
BLOCK_NX2 = 64
BLOCK_NX3 = 1
BLOCK_INDEX_SCHEME = row_major
