# Three-dimensional Sedov blast in the full cube.

PROBLEM_FILE = sedov.cpp
FLUX_SOLVER = hllc

STREAM_DIM = 3
STREAM_GPU = 0

X1MIN = -0.5
X1MAX = 0.5
X2MIN = -0.5
X2MAX = 0.5
X3MIN = -0.5
X3MAX = 0.5
TEND = 0.08
IX1_BC = outflow
OX1_BC = outflow
IX2_BC = outflow
OX2_BC = outflow
IX3_BC = outflow
OX3_BC = outflow

SIM_NX1 = 64
SIM_NX2 = 64
SIM_NX3 = 64

BLOCK_NX1 = 16
BLOCK_NX2 = 16
BLOCK_NX3 = 16
BLOCK_INDEX_SCHEME = row_major
