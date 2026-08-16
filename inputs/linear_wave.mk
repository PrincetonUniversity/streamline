# Settings for streamline parameters

PROBLEM_FILE = linear_wave.cpp
FLUX_SOLVER = hllc
PROBLEM_AXIS = x1

STREAM_DIM = 1
STREAM_GPU = 0

X1MIN = 0.0
X1MAX = 1.0
TEND = 1.0
IX1_BC = periodic
OX1_BC = periodic

SIM_NX1 = 128
SIM_NX2 = 1
SIM_NX3 = 1

BLOCK_NX1 = 64
BLOCK_NX2 = 1
BLOCK_NX3 = 1
BLOCK_INDEX_SCHEME = row_major
