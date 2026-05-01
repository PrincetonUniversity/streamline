#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

#include "boundary.hpp"
#include "hydro.hpp"
#include "mesh.hpp"
#include "parallel.hpp"

namespace {

bool NearlyEqual(const Real a, const Real b, const Real tol = static_cast<Real>(1.0e-10)) {
  return std::abs(a - b) <= tol;
}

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
      passed = passed &&
               NearlyEqual(primitive[ArrayIndex(n)], recovered[ArrayIndex(n)],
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
    config.problem = ProblemKind::uniform;
    Mesh mesh(config, &parallel);
    boundary::ExchangeGhostZones(&mesh);
    const ConstStateView view = mesh.GetStateView(0);
    passed = passed &&
             (view(hydro_index::idn, 0, sim::nghost, 0) > static_cast<Real>(0.0));
  }

  if (parallel.is_root()) {
    std::cout << (passed ? "self-test: PASS" : "self-test: FAIL") << '\n';
  }
  return passed;
}

ProblemKind ParseProblem(const std::string& name) {
  if (name == "sod") {
    return ProblemKind::sod;
  }
  if (name == "kelvin_helmholtz") {
    return ProblemKind::kelvin_helmholtz;
  }
  if (name == "blast") {
    return ProblemKind::blast;
  }
  if (name == "uniform") {
    return ProblemKind::uniform;
  }
  throw std::runtime_error("unknown problem: " + name);
}

}  // namespace

int main(int argc, char** argv) {
  ParallelContext parallel(&argc, &argv);

  SimulationConfig config;
  bool self_test = false;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--self-test") {
      self_test = true;
    } else if (arg == "--final-time" && i + 1 < argc) {
      config.final_time = static_cast<Real>(std::atof(argv[++i]));
    } else if (arg == "--max-steps" && i + 1 < argc) {
      config.max_steps = std::atoi(argv[++i]);
    } else if (arg == "--problem" && i + 1 < argc) {
      config.problem = ParseProblem(argv[++i]);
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
}
