# Settings for streamline parameters

PROBLEM_FILE = double_mach.cpp
FLUX_SOLVER = hllc
EXTRA_DEFS = -DGAMMA=1.4

STREAM_DIM = 2
STREAM_GPU = 0

X1MIN = 0.0
X1MAX = 4.0
X2MIN = 0.0
X2MAX = 1.0
TEND = 0.2
IX1_BC = outflow
OX1_BC = outflow
IX2_BC = reflecting
OX2_BC = outflow

SIM_NX1 = 480
SIM_NX2 = 120
SIM_NX3 = 1

BLOCK_NX1 = 60
BLOCK_NX2 = 60
BLOCK_NX3 = 1
BLOCK_INDEX_SCHEME = row_major
