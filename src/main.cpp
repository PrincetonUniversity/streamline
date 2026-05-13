/**
 * @file main.cpp
 * @brief Command-line entry point, option parsing, and lightweight self-tests.
 */

#include <cmath>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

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

  /**
   * @brief Execute a small correctness smoke test suite.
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
