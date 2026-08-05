# Three-dimensional Sedov blast in one octant.

PROBLEM_FILE = sedov.cpp
FLUX_SOLVER = hllc

STREAM_DIM = 3
STREAM_GPU = 0

X1MIN = 0.0
X1MAX = 0.5
X2MIN = 0.0
X2MAX = 0.5
X3MIN = 0.0
X3MAX = 0.5
TEND = 0.12
IX1_BC = reflecting
OX1_BC = outflow
IX2_BC = reflecting
OX2_BC = outflow
IX3_BC = reflecting
OX3_BC = outflow

SIM_NX1 = 32
SIM_NX2 = 32
SIM_NX3 = 32

BLOCK_NX1 = 16
BLOCK_NX2 = 16
BLOCK_NX3 = 16
BLOCK_INDEX_SCHEME = row_major
