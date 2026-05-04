include settings.mk

ifeq ($(FLUX_SOLVER),hllc)
FLUX_SOLVER_DEF := 0
else ifeq ($(FLUX_SOLVER),llf)
FLUX_SOLVER_DEF := 1
else
$(error FLUX_SOLVER must be one of: hllc, llf)
endif

# General compiler specifications

CXX := mpicxx
CPPFLAGS :=
CXXFLAGS := -O3 -std=c++20 -Wconversion -Werror
LDFLAGS :=
HDF5_SHOW := $(shell h5c++ -show)
HDF5_LDLIBS := $(wordlist 2,$(words $(HDF5_SHOW)),$(HDF5_SHOW))
LDLIBS := $(HDF5_LDLIBS)

# Preliminary definitions

EXE_DIR := bin/
EXECUTABLE := $(EXE_DIR)streamline
CORE_SRC_FILES := $(filter-out src/problem.cpp,$(wildcard src/*.cpp))
PGEN_FILE := src/pgen/$(PROBLEM_FILE)
SRC_FILES := $(CORE_SRC_FILES) $(PGEN_FILE)
HPP_FILES := $(wildcard src/*.hpp)
OBJ_DIR := obj/
OBJ_FILES := $(addprefix $(OBJ_DIR),$(notdir $(SRC_FILES:.cpp=.o)))
SRC_PREFIX := src/
SRC_DIRS := $(dir $(SRC_FILES))
VPATH := $(SRC_DIRS)
DEFS := -DSTREAM_DIM=$(STREAM_DIM) -DSTREAM_GPU=$(STREAM_GPU) \
        -DSTREAM_FLUX=$(FLUX_SOLVER_DEF) \
        -DSIM_NX1=$(SIM_NX1) -DSIM_NX2=$(SIM_NX2) -DSIM_NX3=$(SIM_NX3) \
        -DBLOCK_NX1=$(BLOCK_NX1) -DBLOCK_NX2=$(BLOCK_NX2) -DBLOCK_NX3=$(BLOCK_NX3)

# Generally useful targets

.PHONY : all dirs clean test regression

all : dirs $(EXECUTABLE)

objs : dirs $(OBJ_FILES)

dirs : $(EXE_DIR) $(OBJ_DIR)

# For debugging variables in Makefile, e.g. by "make print-GCOV_FILES"

print-%  : ; @echo $* = $($*)

$(EXE_DIR):
	mkdir -p $(EXE_DIR)

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

# Link objects into executable

$(EXECUTABLE) : $(OBJ_FILES)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(DEFS) -o $@ $(OBJ_FILES) $(LDFLAGS) $(LDLIBS)

# Create objects from source files

$(OBJ_DIR)%.o : %.cpp $(HPP_FILES)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(DEFS) -c $< -o $@

test : all
	OMPI_MCA_btl=self $(EXECUTABLE) --self-test

regression :
	python3 tests/regression/run_tests.py

clean :
	rm -rf $(OBJ_DIR)*
	rm -rf $(EXECUTABLE)
