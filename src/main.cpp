/**
 * @file main.cpp
 * @brief Command-line entry point and option parsing.
 */

#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

#include "boundary.hpp"
#include "decs.hpp"
#include "mesh.hpp"
#include "parallel.hpp"
#include "self_tests.hpp"

namespace {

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
