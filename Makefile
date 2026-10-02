# Makefile for the streamline project

# External tools/executables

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
PERFORMANCE_HISTORY_FILE ?= performance-history/history/dev.jsonl
PERFORMANCE_DOC_SOURCE := artifacts/docs/performance.dox
PERFORMANCE_EARLIEST_COMMIT ?=
PERFORMANCE_COMMIT_BLACKLIST ?=
XHOST ?= xhost

# Setup file

# Prefer the ignored local settings file when present; otherwise use the public
# Sod preset so a fresh checkout has a working default configuration.
SETUP ?= $(if $(wildcard settings.mk),settings.mk,inputs/sod.mk)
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

define problem_axis_code
$(if $(filter x1,$(1)),0,$(if $(filter x2,$(1)),1,$(if $(filter x3,$(1)),2,$(error PROBLEM_AXIS must be x1, x2, or x3 (got '$(1)')))))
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

PROBLEM_AXIS ?= x1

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
        -DBLOCK_INDEX_SCHEME=$(call block_index_scheme_code,$(BLOCK_INDEX_SCHEME)) \
        -DPROBLEM_AXIS=$(call problem_axis_code,$(PROBLEM_AXIS))
CPP_STYLE_FILES := $(shell find src python_bindings -type f \( -name '*.cpp' -o -name '*.hpp' \) | sort)
PY_STYLE_FILES := $(shell find tests tools -type f -name '*.py' | sort)
# By default, C++ style checks are incremental. Use STYLE_ALL=1 to check the
# entire C++ tree, e.g. `make style STYLE_ALL=1`.
STYLE_ALL ?= 0
ifeq ($(STYLE_ALL),1)
CPP_STYLE_CHECK_FILES := $(CPP_STYLE_FILES)
else
CPP_CHANGED_FILES := $(shell $(GIT) diff --name-only --diff-filter=ACMR HEAD -- src python_bindings) $(shell $(GIT) ls-files --others --exclude-standard -- src python_bindings)
CPP_STYLE_CHECK_FILES := $(filter %.cpp %.hpp,$(sort $(CPP_CHANGED_FILES)))
endif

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
TIDY_CPP_CHECK_FILES := $(filter-out python_bindings/streamline_hydro_pybind.cpp,$(CPP_STYLE_CHECK_FILES))

PYBIND_PYTHON := $(PROJECT_PYTHON)
REGRESSION_ARGS ?=

# Generally useful targets

.PHONY : all dirs clean test regression performance regression-fast regression-metadata regression-gpu-build vis-test harness-test pybind pybind-test format-check format-fix \
         tidy clang-tidy ruff style check-all full-test test-all docs docs-no-vis docs-check docs-file-list-check performance-docs
.NOTPARALLEL: check-all full-test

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

$(OBJ_DIR)%.o : %.cpp $(HPP_FILES) $(SETUP_FILE)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(DEFS) -c $< -o $@

DOCS_STYLE_PREREQS := $(TIDY_CPP_STYLE_FILES) $(PY_STYLE_FILES)

docs: DOCS_COPY_VIS=1
docs-no-vis: DOCS_COPY_VIS=0

docs: vis-test
docs docs-no-vis: performance-docs $(DOCS_STYLE_PREREQS)
	@mkdir -p $(dir $(DOXY_WARN_LOG))
	@$(DOXYGEN) $(DOXYFILE); status=$$?; \
	if [ -s "$(DOXY_WARN_LOG)" ]; then \
		printf '\nDoxygen warnings/errors from %s:\n' "$(DOXY_WARN_LOG)"; \
		cat "$(DOXY_WARN_LOG)"; \
	fi; \
	if [ $$status -eq 0 ] && [ "$(DOCS_COPY_VIS)" = "1" ]; then \
		mkdir -p "$(DOC_HTML_DIR)/vis"; \
		cp "$(VIS_ARTIFACT_DIR)"/*.png "$(DOC_HTML_DIR)/vis/"; \
	fi; \
	exit $$status

performance-docs:
	$(PROJECT_PYTHON) tools/generate_performance_docs.py \
		--history "$(PERFORMANCE_HISTORY_FILE)" --output "$(PERFORMANCE_DOC_SOURCE)" \
		$(if $(PERFORMANCE_EARLIEST_COMMIT),--earliest-commit "$(PERFORMANCE_EARLIEST_COMMIT)") \
		$(foreach commit,$(PERFORMANCE_COMMIT_BLACKLIST),--blacklist "$(commit)")

docs-file-list-check : docs
	$(PROJECT_PYTHON) gen_docs/check_file_list.py artifacts/docs/html $(CPP_STYLE_FILES) $(PY_STYLE_FILES)

docs-check : docs docs-file-list-check

test : all
	OMPI_MCA_btl=self $(EXECUTABLE) --self-test

regression :
	$(PROJECT_PYTHON) tests/regression/run_tests.py $(REGRESSION_ARGS)

performance :
	$(PROJECT_PYTHON) tests/performance/kh_3d.py
	$(PROJECT_PYTHON) tests/performance/linear_wave_1d.py

regression-metadata :
	$(PROJECT_PYTHON) tests/regression/run_tests.py --log-level info pgen/coverage_manifest

regression-fast : regression-metadata

regression-gpu-build :
	$(PROJECT_PYTHON) tests/regression/run_tests.py --log-level info pgen/build_modes

vis-test :
	$(PROJECT_PYTHON) tests/regression/run_tests.py $(REGRESSION_ARGS) vis

pybind :
	$(PYBIND_PYTHON) tools/build_pybind_module.py

pybind-test : pybind
	$(PYBIND_PYTHON) -m unittest discover -s tests/python -p 'test_*.py' -q

harness-test :
	$(PROJECT_PYTHON) -m unittest discover -s tests/regression -p 'test_*.py' -q

format-check :
	@if [ -z "$(strip $(CPP_STYLE_CHECK_FILES))" ]; then \
		echo "No modified or untracked C++ files to format-check (use STYLE_ALL=1 for all files)."; \
		exit 0; \
	fi; \
	status=0; \
	for file in $(CPP_STYLE_CHECK_FILES); do \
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
	@if [ -z "$(strip $(TIDY_CPP_CHECK_FILES))" ]; then \
		echo "No modified or untracked C++ files to tidy (use STYLE_ALL=1 for all files)."; \
	else \
		$(CLANG_TIDY) --quiet $(TIDY_CPP_CHECK_FILES) -- $(CPPFLAGS) $(PYBIND11_TIDY_INCLUDES) $(CXXFLAGS) $(DEFS); \
	fi

clang-tidy : tidy

ruff :
	$(RUFF) check $(PY_STYLE_FILES)

style :
	$(MAKE) tidy
	$(MAKE) format-check
	$(MAKE) ruff

# Complete quality gate: executable tests, full-tree style, and documentation.
check-all :
	env -u MAKEFLAGS -u MFLAGS -u MAKELEVEL $(PROJECT_PYTHON) tests/regression/run_tests.py
	$(MAKE) harness-test
	$(MAKE) test
	$(MAKE) pybind-test
	$(MAKE) style STYLE_ALL=1
	$(MAKE) docs-check

# Compatibility alias for the former complete quality-gate target name.
full-test : check-all

# Diagnostic test runner: execute all executable test stages and summarize all failures.
test-all :
	$(PROJECT_PYTHON) tools/run_test_all.py

clean :
	rm -rf $(OBJ_DIR)*
	rm -rf $(EXECUTABLE)
