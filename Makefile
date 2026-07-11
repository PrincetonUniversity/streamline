# Makefile for the streamline project

# External tools/executables

PATH := /Users/msbc/environments/work-env/.venv/bin:/opt/homebrew/bin:/opt/homebrew/opt/open-mpi/bin:/opt/homebrew/opt/hdf5/bin:/usr/local/bin:/usr/local/opt/open-mpi/bin:/usr/local/opt/hdf5/bin:$(PATH)
export PATH

PYTHON ?= python3
CLANG_FORMAT ?= clang-format
CLANG_TIDY ?= clang-tidy
RUFF ?= ruff
GIT ?= git
DOXYGEN ?= doxygen
UV ?= uv
UV_CACHE_DIR ?= $(CURDIR)/artifacts/uv-cache
XDG_CACHE_HOME ?= $(CURDIR)/artifacts/.cache
MPLCONFIGDIR ?= $(CURDIR)/artifacts/matplotlib
PROJECT_PYTHON_ENV := env XDG_CACHE_HOME=$(XDG_CACHE_HOME) MPLCONFIGDIR=$(MPLCONFIGDIR)

# Configuration settings

DOXYFILE ?= gen_docs/Doxyfile
DOXY_WARN_LOG ?= artifacts/docs/doxygen-warnings.log
VIS_ARTIFACT_DIR ?= artifacts/vis
DOC_HTML_DIR ?= artifacts/docs/html
XHOST ?= xhost

# Setup file

SETUP ?= settings.mk
ifeq ($(SETUP),settings.mk)
SETUP_FILE := settings.mk
else ifneq ($(wildcard $(SETUP)),)
SETUP_FILE := $(SETUP)
else ifneq ($(wildcard inputs/$(SETUP)),)
SETUP_FILE := inputs/$(SETUP)
else ifneq ($(wildcard inputs/$(SETUP).mk),)
SETUP_FILE := inputs/$(SETUP).mk
else
$(error SETUP must name settings.mk, an existing .mk file, or an input preset under inputs/)
endif

include $(SETUP_FILE)

# Default values

EXTRA_DEFS ?=
EXTRA_CPPFLAGS ?=
EXTRA_CXXFLAGS ?=
EXTRA_LDFLAGS ?=
EXTRA_LDLIBS ?=
X1MIN ?= 0.0
X1MAX ?= 1.0
X2MIN ?= 0.0
X2MAX ?= 1.0
X3MIN ?= 0.0
X3MAX ?= 1.0
TEND ?= 0.05

IX1_BC ?= outflow
OX1_BC ?= outflow
IX2_BC ?= outflow
OX2_BC ?= outflow
IX3_BC ?= outflow
OX3_BC ?= outflow

define boundary_code
$(if $(filter periodic,$(1)),0,$(if $(filter outflow,$(1)),1,$(if $(filter reflecting,$(1)),2,$(error boundary must be one of: periodic, outflow, reflecting (got '$(1)')))))
endef

define block_index_scheme_code
$(if $(filter row_major,$(1)),0,$(if $(filter morton z_order,$(1)),1,$(if $(filter hilbert,$(1)),2,$(error BLOCK_INDEX_SCHEME must be one of: row_major, morton, z_order, hilbert (got '$(1)')))))
endef

# Compiler choice

ifndef COMPILER_CHOICE
CXX_VERSION_TEXT := $(shell c++ --version 2>&1 | tr '[:upper:]' '[:lower:]')

ifneq ($(findstring apple clang,$(CXX_VERSION_TEXT)),)
COMPILER_CHOICE := clang++-apple
else ifneq ($(findstring intel,$(CXX_VERSION_TEXT)),)
COMPILER_CHOICE := icpx
else ifneq ($(findstring oneapi,$(CXX_VERSION_TEXT)),)
COMPILER_CHOICE := icpx
else ifneq ($(findstring icpx,$(CXX_VERSION_TEXT)),)
COMPILER_CHOICE := icpx
else ifneq ($(findstring clang,$(CXX_VERSION_TEXT)),)
COMPILER_CHOICE := clang++
else ifneq ($(findstring g++,$(CXX_VERSION_TEXT)),)
COMPILER_CHOICE := g++
else ifneq ($(findstring gcc,$(CXX_VERSION_TEXT)),)
COMPILER_CHOICE := g++
else
COMPILER_CHOICE := g++
endif
endif  # ifndef COMPILER_CHOICE

# Compiler flags/specifications

ifeq ($(COMPILER_CHOICE),g++)
COMPILER_BASE_FLAGS := -O3 -std=c++20
else ifeq ($(COMPILER_CHOICE),g++-simd)
COMPILER_BASE_FLAGS := -O3 -std=c++20 -fopenmp-simd -fwhole-program -flto -ffast-math -march=native -fprefetch-loop-arrays
else ifeq ($(COMPILER_CHOICE),icpx)
COMPILER_BASE_FLAGS := -O3 -std=c++20 -ipo -xhost -qopenmp-simd -Wno-tautological-constant-compare -Wno-array-bounds
else ifeq ($(COMPILER_CHOICE),clang++)
COMPILER_BASE_FLAGS := -O3 -std=c++20 -flto
else ifeq ($(COMPILER_CHOICE),clang++-simd)
COMPILER_BASE_FLAGS := -O3 -std=c++20 -flto -fopenmp-simd
else ifeq ($(COMPILER_CHOICE),clang++-apple)
COMPILER_BASE_FLAGS := -O3 -std=c++20
else
$(error COMPILER_CHOICE must be one of: g++, g++-simd, icpx, clang++, clang++-simd, clang++-apple)
endif

# General compiler specifications

CXX = mpicxx
CPPFLAGS := -Isrc -DOMPI_SKIP_MPICXX=1 -DMPICH_SKIP_MPICXX=1
CXXFLAGS := $(COMPILER_BASE_FLAGS) -Wconversion -Werror $(EXTRA_CXXFLAGS)
MPI_SHOW := $(strip $(shell PATH="$(PATH)" sh -c '\
	if command -v mpicxx >/dev/null 2>&1; then \
		mpicxx --showme:compile; \
	elif command -v mpic++ >/dev/null 2>&1; then \
		mpic++ --showme:compile; \
	fi'))
MPI_CPPFLAGS := $(filter -I%,$(MPI_SHOW))
HDF5_SHOW := $(strip $(shell PATH="$(PATH)" sh -c '\
	if command -v h5pcc >/dev/null 2>&1; then \
		h5pcc -show; \
	elif pkg-config --exists hdf5-openmpi >/dev/null 2>&1; then \
		printf "%s %s" "$$(pkg-config --cflags hdf5-openmpi)" "$$(pkg-config --libs hdf5-openmpi)"; \
	elif command -v h5c++ >/dev/null 2>&1; then \
		h5c++ -show; \
	elif pkg-config --exists hdf5 >/dev/null 2>&1; then \
		printf "%s %s" "$$(pkg-config --cflags hdf5)" "$$(pkg-config --libs hdf5)"; \
	fi'))
HDF5_CPPFLAGS := $(filter -I%,$(HDF5_SHOW))
HDF5_LDFLAGS := $(filter -L% -Wl%,$(HDF5_SHOW))
HDF5_LDLIBS := $(filter-out %/mpicc %/mpicxx %/mpic++,$(filter -l% /%,$(HDF5_SHOW)))
CPPFLAGS += $(MPI_CPPFLAGS) $(HDF5_CPPFLAGS) $(EXTRA_CPPFLAGS)
LDFLAGS := $(HDF5_LDFLAGS) $(EXTRA_LDFLAGS)
LDLIBS := $(HDF5_LDLIBS) $(EXTRA_LDLIBS)

# Flux solver

ifeq ($(FLUX_SOLVER),hllc)
FLUX_SRC_FILE := src/flux/flux_hllc.cpp
else ifeq ($(FLUX_SOLVER),llf)
FLUX_SRC_FILE := src/flux/flux_llf.cpp
else
$(error FLUX_SOLVER must be one of: hllc, llf)
endif

# Preliminary definitions

EXE_DIR := bin/
EXECUTABLE := $(EXE_DIR)streamline
CORE_SRC_FILES := $(filter-out src/problem.cpp,$(wildcard src/*.cpp))
PGEN_FILE := src/pgen/$(PROBLEM_FILE)
SRC_FILES := $(CORE_SRC_FILES) $(FLUX_SRC_FILE) $(PGEN_FILE)
HPP_FILES := $(wildcard src/*.hpp) $(wildcard src/flux/*.hpp)
OBJ_DIR := obj/
OBJ_FILES := $(addprefix $(OBJ_DIR),$(notdir $(SRC_FILES:.cpp=.o)))
SRC_PREFIX := src/
SRC_DIRS := $(sort $(dir $(SRC_FILES)))
VPATH := $(SRC_DIRS)
DEFS := $(EXTRA_DEFS) -DSTREAM_DIM=$(STREAM_DIM) -DSTREAM_GPU=$(STREAM_GPU) \
        -DSIM_NX1=$(SIM_NX1) -DSIM_NX2=$(SIM_NX2) -DSIM_NX3=$(SIM_NX3) \
        -DSIM_TEND=$(TEND) \
        -DDOMAIN_X1_MIN=$(X1MIN) -DDOMAIN_X1_MAX=$(X1MAX) \
        -DDOMAIN_X2_MIN=$(X2MIN) -DDOMAIN_X2_MAX=$(X2MAX) \
        -DDOMAIN_X3_MIN=$(X3MIN) -DDOMAIN_X3_MAX=$(X3MAX) \
        -DBOUNDARY_X1_LOWER=$(call boundary_code,$(IX1_BC)) \
        -DBOUNDARY_X1_UPPER=$(call boundary_code,$(OX1_BC)) \
        -DBOUNDARY_X2_LOWER=$(call boundary_code,$(IX2_BC)) \
        -DBOUNDARY_X2_UPPER=$(call boundary_code,$(OX2_BC)) \
        -DBOUNDARY_X3_LOWER=$(call boundary_code,$(IX3_BC)) \
        -DBOUNDARY_X3_UPPER=$(call boundary_code,$(OX3_BC)) \
        -DBLOCK_NX1=$(BLOCK_NX1) -DBLOCK_NX2=$(BLOCK_NX2) -DBLOCK_NX3=$(BLOCK_NX3) \
        -DBLOCK_INDEX_SCHEME=$(call block_index_scheme_code,$(BLOCK_INDEX_SCHEME))
CPP_STYLE_FILES := $(shell find src python_bindings -type f \( -name '*.cpp' -o -name '*.hpp' \) | sort)
PY_STYLE_FILES := $(shell find tests tools -type f -name '*.py' | sort)

ifeq ($(wildcard pyproject.toml),pyproject.toml)
ifneq ($(shell command -v $(UV) 2>/dev/null),)
PROJECT_PYTHON := $(PROJECT_PYTHON_ENV) UV_CACHE_DIR=$(UV_CACHE_DIR) $(UV) run python
else
PROJECT_PYTHON := $(PROJECT_PYTHON_ENV) $(PYTHON)
endif
else
PROJECT_PYTHON := $(PROJECT_PYTHON_ENV) $(PYTHON)
endif

PYBIND11_TIDY_INCLUDES := $(shell $(PROJECT_PYTHON) -m pybind11 --includes 2>/dev/null)
ifeq ($(strip $(PYBIND11_TIDY_INCLUDES)),)
TIDY_CPP_STYLE_FILES := $(filter-out python_bindings/streamline_hydro_pybind.cpp,$(CPP_STYLE_FILES))
else
TIDY_CPP_STYLE_FILES := $(CPP_STYLE_FILES)
endif

PYBIND_PYTHON := $(PROJECT_PYTHON)
REGRESSION_ARGS ?=

# Generally useful targets

.PHONY : all dirs clean test regression vis-test pybind pybind-test format-check format-fix \
         tidy clang-tidy ruff style full-test test-all docs docs-check docs-file-list-check
.NOTPARALLEL: full-test

all : dirs $(EXECUTABLE)

objs : dirs $(OBJ_FILES)

dirs : $(EXE_DIR) $(OBJ_DIR)

# For debugging variables in Makefile, e.g. by "make print-CPP_STYLE_FILES"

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

docs : vis-test $(TIDY_CPP_STYLE_FILES) $(PY_STYLE_FILES)
	@mkdir -p $(dir $(DOXY_WARN_LOG))
	@$(DOXYGEN) $(DOXYFILE); status=$$?; \
	if [ -s "$(DOXY_WARN_LOG)" ]; then \
		printf '\nDoxygen warnings/errors from %s:\n' "$(DOXY_WARN_LOG)"; \
		cat "$(DOXY_WARN_LOG)"; \
	fi; \
	if [ $$status -eq 0 ]; then \
		mkdir -p "$(DOC_HTML_DIR)/vis"; \
		cp "$(VIS_ARTIFACT_DIR)"/*.png "$(DOC_HTML_DIR)/vis/"; \
	fi; \
	exit $$status

docs-file-list-check : docs
	$(PROJECT_PYTHON) gen_docs/check_file_list.py artifacts/docs/html $(CPP_STYLE_FILES) $(PY_STYLE_FILES)

docs-check : docs docs-file-list-check

test : all
	OMPI_MCA_btl=self $(EXECUTABLE) --self-test

regression :
	$(PROJECT_PYTHON) tests/regression/run_tests.py $(REGRESSION_ARGS)

vis-test :
	$(PROJECT_PYTHON) tests/regression/run_tests.py $(REGRESSION_ARGS) vis

pybind :
	$(PYBIND_PYTHON) tools/build_pybind_module.py

pybind-test : pybind
	$(PYBIND_PYTHON) -m unittest discover -s tests/python -p 'test_*.py' -q

format-check :
	@status=0; \
	for file in $(CPP_STYLE_FILES); do \
		tmp=$$(mktemp); \
		$(CLANG_FORMAT) "$$file" > "$$tmp"; \
		if ! diff -u "$$file" "$$tmp"; then \
			status=1; \
		fi; \
		rm -f "$$tmp"; \
	done; \
	exit $$status

format-fix :
	$(GIT) ls-files '*.c' '*.cpp' '*.h' '*.hpp' | xargs $(CLANG_FORMAT) -i

tidy :
	$(CLANG_TIDY) $(TIDY_CPP_STYLE_FILES) -- $(CPPFLAGS) $(PYBIND11_TIDY_INCLUDES) $(CXXFLAGS) $(DEFS)

clang-tidy : tidy

ruff :
	$(RUFF) check $(PY_STYLE_FILES)

style :
	$(MAKE) ruff
	$(MAKE) tidy
	$(MAKE) format-check

full-test :
	env -u MAKEFLAGS -u MFLAGS -u MAKELEVEL $(PROJECT_PYTHON) tests/regression/run_tests.py
	$(MAKE) test
	$(MAKE) pybind-test
	$(MAKE) style
	$(MAKE) docs-check

test-all :
	$(PROJECT_PYTHON) tools/run_test_all.py

clean :
	rm -rf $(OBJ_DIR)*
	rm -rf $(EXECUTABLE)
