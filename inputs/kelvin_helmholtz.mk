# Settings for streamline parameters

PROBLEM_FILE = kelvin_helmholtz.cpp
FLUX_SOLVER = hllc

STREAM_DIM = 2
STREAM_GPU = 0

X1MIN = 0.0
X1MAX = 1.0
X2MIN = 0.0
X2MAX = 1.0
TEND = 0.05
IX1_BC = periodic
OX1_BC = periodic
IX2_BC = periodic
OX2_BC = periodic

SIM_NX1 = 128
SIM_NX2 = 128
SIM_NX3 = 32

BLOCK_NX1 = 64
BLOCK_NX2 = 64
BLOCK_NX3 = 32
BLOCK_INDEX_SCHEME = row_major
