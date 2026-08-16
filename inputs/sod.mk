# Settings for streamline parameters

PROBLEM_FILE = sod.cpp
FLUX_SOLVER = hllc
PROBLEM_AXIS = x1

STREAM_DIM = 2
STREAM_GPU = 0

X1MIN = 0.0
X1MAX = 1.0
X2MIN = 0.0
X2MAX = 1.0
TEND = 0.2
IX1_BC = outflow
OX1_BC = outflow
IX2_BC = outflow
OX2_BC = outflow

SIM_NX1 = 128
SIM_NX2 = 128
SIM_NX3 = 32

BLOCK_NX1 = 64
BLOCK_NX2 = 64
BLOCK_NX3 = 32
BLOCK_INDEX_SCHEME = row_major
