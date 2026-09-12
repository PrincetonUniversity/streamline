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
 * @return Zero on success and nonzero on parsing, runtime, or self-test failure.
 */
int main(int argc, char** argv) {
  try {
    ParallelContext parallel(&argc, &argv);

    SimulationConfig config;
    bool self_test = false;
    for (int i = 1; i < argc; ++i) {
      const std::string arg = argv[i];
      const auto require_value = [&](const std::string& option) -> std::string {
        if (i + 1 >= argc) {
          throw std::runtime_error("missing value for option: " + option);
        }
        return argv[++i];
      };
      if (arg == "--self-test") {
        self_test = true;
      } else if (arg == "--final-time") {
        config.final_time = static_cast<Real>(std::stod(require_value(arg)));
      } else if (arg == "--max-steps") {
        config.max_steps = std::stoi(require_value(arg));
      } else if (arg == "--output-interval") {
        config.output_interval = std::stoi(require_value(arg));
      } else if (arg == "--x1-boundary") {
        const BoundaryType boundary = ParseBoundary(require_value(arg));
        config.boundaries.lower[0] = boundary;
        config.boundaries.upper[0] = boundary;
      } else if (arg == "--x2-boundary") {
        const BoundaryType boundary = ParseBoundary(require_value(arg));
        config.boundaries.lower[1] = boundary;
        config.boundaries.upper[1] = boundary;
      } else if (arg == "--x3-boundary") {
        const BoundaryType boundary = ParseBoundary(require_value(arg));
        config.boundaries.lower[2] = boundary;
        config.boundaries.upper[2] = boundary;
      } else if (arg == "--output-prefix") {
        config.output_prefix = require_value(arg);
      } else {
        throw std::runtime_error("unknown option: " + arg);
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
