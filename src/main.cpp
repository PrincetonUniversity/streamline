/**
 * @file main.cpp
 * @brief Command-line entry point, option parsing, and lightweight self-tests.
 */

#include <array>
#include <cmath>
#include <cstddef>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "boundary.hpp"
#include "decs.hpp"
#include "hydro.hpp"
#include "mesh.hpp"
#include "parallel.hpp"

namespace {

  /**
   * @brief Compare two scalars with an absolute tolerance.
   * @param a First value.
   * @param b Second value.
   * @param tol Allowed absolute difference.
   * @return `true` when the values differ by at most `tol`.
   */
  bool NearlyEqual(const Real a, const Real b,
                   const Real tol = static_cast<Real>(1.0e-10)) {
    return std::abs(a - b) <= tol;
  }

  /**
   * @brief Parse a boundary-condition name accepted by the command line.
   * @param name Boundary-condition string.
   * @return Parsed boundary enum.
   * @throws std::runtime_error if the name is unknown.
   */
  BoundaryType ParseBoundary(const std::string& name) {
    if (name == "periodic") {
      return BoundaryType::periodic;
    }
    if (name == "outflow") {
      return BoundaryType::outflow;
    }
    if (name == "reflecting") {
      return BoundaryType::reflecting;
    }
    throw std::runtime_error("unknown boundary: " + name);
  }

  SimulationConfig BlockIndexTestConfig() {
    SimulationConfig config;
    if constexpr (sim::ndim == 1) {
      config.nx1 = 4 * block::nx1;
      config.nx2 = 1;
      config.nx3 = 1;
    } else if constexpr (sim::ndim == 2) {
      config.nx1 = 3 * block::nx1;
      config.nx2 = 2 * block::nx2;
      config.nx3 = 1;
    } else {
      config.nx1 = 3 * block::nx1;
      config.nx2 = 2 * block::nx2;
      config.nx3 = 2 * block::nx3;
    }
    config.max_steps = 0;
    config.output_interval = 0;
    return config;
  }

  std::vector<std::array<int, 3>> ExpectedBlockOrder() {
    if constexpr (sim::ndim == 1) {
      return {{{0, 0, 0}}, {{1, 0, 0}}, {{2, 0, 0}}, {{3, 0, 0}}};
    }

    switch (block_index::scheme) {
      case BlockIndexScheme::row_major:
        if constexpr (sim::ndim == 2) {
          return {{{0, 0, 0}}, {{1, 0, 0}}, {{2, 0, 0}},
                  {{0, 1, 0}}, {{1, 1, 0}}, {{2, 1, 0}}};
        }
        return {{{0, 0, 0}}, {{1, 0, 0}}, {{2, 0, 0}}, {{0, 1, 0}},
                {{1, 1, 0}}, {{2, 1, 0}}, {{0, 0, 1}}, {{1, 0, 1}},
                {{2, 0, 1}}, {{0, 1, 1}}, {{1, 1, 1}}, {{2, 1, 1}}};
      case BlockIndexScheme::morton:
        if constexpr (sim::ndim == 2) {
          return {{{0, 0, 0}}, {{1, 0, 0}}, {{0, 1, 0}},
                  {{1, 1, 0}}, {{2, 0, 0}}, {{2, 1, 0}}};
        }
        return {{{0, 0, 0}}, {{1, 0, 0}}, {{0, 1, 0}}, {{1, 1, 0}},
                {{0, 0, 1}}, {{1, 0, 1}}, {{0, 1, 1}}, {{1, 1, 1}},
                {{2, 0, 0}}, {{2, 1, 0}}, {{2, 0, 1}}, {{2, 1, 1}}};
      case BlockIndexScheme::hilbert:
        if constexpr (sim::ndim == 2) {
          return {{{0, 0, 0}}, {{1, 0, 0}}, {{1, 1, 0}},
                  {{0, 1, 0}}, {{2, 1, 0}}, {{2, 0, 0}}};
        }
        return {};
    }
    return {};
  }

  bool CheckLowerX1Boundary(const ParallelContext& parallel) {
    SimulationConfig config;
    config.nx1 = block::nx1;
    config.nx2 = (sim::ndim >= 2) ? block::nx2 : 1;
    config.nx3 = (sim::ndim >= 3) ? block::nx3 : 1;
    config.max_steps = 0;
    config.output_interval = 0;
    Mesh mesh(config, &parallel);
    if (mesh.local_blocks().empty()) {
      return true;
    }

    MeshBlock& block = mesh.local_blocks().front();
    const auto cell_value = [](const int n, const int k, const int j, const int i) {
      return static_cast<Real>(((n + 1) * 100000) + (k * 1000) + (j * 100) + i);
    };
    const auto seed = [&]() {
      for (int n = 0; n < sim::nvar; ++n) {
        for (int k = 0; k < block::total_nx3; ++k) {
          for (int j = 0; j < block::total_nx2; ++j) {
            for (int i = 0; i < block::total_nx1; ++i) {
              block.conserved(n, k, j, i) = cell_value(n, k, j, i);
            }
          }
        }
      }
    };
    const auto check = [&](const BoundaryType type) {
      seed();
      boundary::FillPhysicalBoundary(&block, Face::x1_lower, type);
      for (int n = 0; n < sim::nvar; ++n) {
        for (int k = 0; k < block::total_nx3; ++k) {
          for (int j = 0; j < block::total_nx2; ++j) {
            for (int offset = 0; offset < sim::nghost; ++offset) {
              const int source = (type == BoundaryType::outflow)
                                     ? sim::nghost
                                     : (sim::nghost + sim::nghost - 1 - offset);
              Real expected = cell_value(n, k, j, source);
              if (type == BoundaryType::reflecting &&
                  n == hydro_index::MomentumIndex(0)) {
                expected = -expected;
              }
              if (!NearlyEqual(block.conserved(n, k, j, offset), expected)) {
                return false;
              }
            }
          }
        }
      }
      return true;
    };
    return check(BoundaryType::outflow) && check(BoundaryType::reflecting);
  }

  bool CheckBlockIndexing(const ParallelContext& parallel) {
    SimulationConfig config = BlockIndexTestConfig();
    Mesh mesh(config, &parallel);
    const int total_blocks = mesh.total_blocks();
    std::vector<int> gid_to_linear(static_cast<std::size_t>(total_blocks), -1);

    for (int bk = 0; bk < mesh.block_counts()[2]; ++bk) {
      for (int bj = 0; bj < mesh.block_counts()[1]; ++bj) {
        for (int bi = 0; bi < mesh.block_counts()[0]; ++bi) {
          const std::array<int, 3> logical{bi, bj, bk};
          const int gid = mesh.GlobalIdOfBlock(logical);
          if (gid < 0 || gid >= total_blocks) {
            return false;
          }
          const auto gid_index = static_cast<std::size_t>(gid);
          if (gid_to_linear[gid_index] != -1) {
            return false;
          }
          gid_to_linear[gid_index] =
              bi + (mesh.block_counts()[0] * (bj + (mesh.block_counts()[1] * bk)));
          if (mesh.RankOfBlock(logical) != mesh.BlockOwner(gid)) {
            return false;
          }
        }
      }
    }

    for (const int entry : gid_to_linear) {
      if (entry < 0) {
        return false;
      }
    }

    const std::vector<std::array<int, 3>> expected = ExpectedBlockOrder();
    for (std::size_t gid = 0; gid < expected.size(); ++gid) {
      const std::array<int, 3>& logical = expected[gid];
      if (mesh.GlobalIdOfBlock(logical) != static_cast<int>(gid)) {
        return false;
      }
    }
    return true;
  }

  /**
   * @brief Execute a small correctness test suite.
   * @param parallel MPI context used to coordinate diagnostics and collective operations.
   * @return `true` when all self-tests pass.
   */
  bool RunSelfTests(const ParallelContext& parallel) {
    bool passed = true;

    {
      HydroState primitive{};
      primitive[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
      primitive[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(0.25);
      if constexpr (sim::ndim >= 2) {
        primitive[ArrayIndex(hydro_index::iv2)] = static_cast<Real>(-0.1);
      }
      if constexpr (sim::ndim >= 3) {
        primitive[ArrayIndex(hydro_index::iv3)] = static_cast<Real>(0.05);
      }
      primitive[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1.5);
      const HydroState conserved = hydro::PrimitiveToConserved(primitive);
      const HydroState recovered = hydro::ConservedToPrimitive(conserved);
      for (int n = 0; n < sim::nvar; ++n) {
        passed = passed && NearlyEqual(primitive[ArrayIndex(n)], recovered[ArrayIndex(n)],
                                       static_cast<Real>(1.0e-9));
      }
    }

    {
      SimulationConfig config;
      config.nx1 = block::nx1;
      config.nx2 = (sim::ndim >= 2) ? block::nx2 : 1;
      config.nx3 = (sim::ndim >= 3) ? block::nx3 : 1;
      config.max_steps = 1;
      config.output_interval = 0;
      Mesh mesh(config, &parallel);
      boundary::ExchangeGhostZones(&mesh);
      const ConstStateView view = mesh.GetStateView(0);
      passed =
          passed && (view(hydro_index::idn, 0, sim::nghost, 0) > static_cast<Real>(0.0));
    }

    passed = passed && CheckLowerX1Boundary(parallel);
    passed = passed && CheckBlockIndexing(parallel);

    if (parallel.is_root()) {
      std::cout << (passed ? "self-test: PASS" : "self-test: FAIL") << '\n';
    }
    return passed;
  }

}  // namespace

/**
 * @brief Parse command-line options, optionally run self-tests, and execute the
 * simulation.
 * @param argc Command-line argument count.
 * @param argv Command-line argument vector.
 * @return Zero on success and nonzero on self-test failure.
 */
int main(int argc, char** argv) {
  try {
    ParallelContext parallel(&argc, &argv);

    SimulationConfig config;
    bool self_test = false;
    for (int i = 1; i < argc; ++i) {
      const std::string arg = argv[i];
      if (arg == "--self-test") {
        self_test = true;
      } else if (arg == "--final-time" && i + 1 < argc) {
        config.final_time = static_cast<Real>(std::stod(argv[++i]));
      } else if (arg == "--max-steps" && i + 1 < argc) {
        config.max_steps = std::stoi(argv[++i]);
      } else if (arg == "--output-interval" && i + 1 < argc) {
        config.output_interval = std::stoi(argv[++i]);
      } else if (arg == "--x1-boundary" && i + 1 < argc) {
        const BoundaryType boundary = ParseBoundary(argv[++i]);
        config.boundaries.lower[0] = boundary;
        config.boundaries.upper[0] = boundary;
      } else if (arg == "--x2-boundary" && i + 1 < argc) {
        const BoundaryType boundary = ParseBoundary(argv[++i]);
        config.boundaries.lower[1] = boundary;
        config.boundaries.upper[1] = boundary;
      } else if (arg == "--x3-boundary" && i + 1 < argc) {
        const BoundaryType boundary = ParseBoundary(argv[++i]);
        config.boundaries.lower[2] = boundary;
        config.boundaries.upper[2] = boundary;
      } else if (arg == "--output-prefix" && i + 1 < argc) {
        config.output_prefix = argv[++i];
      }
    }

    if (self_test) {
      return RunSelfTests(parallel) ? 0 : 1;
    }

    Mesh mesh(config, &parallel);
    mesh.Run();
    if (parallel.is_root()) {
      std::cout << "completed step=" << mesh.step() << " time=" << mesh.time() << '\n';
    }
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
