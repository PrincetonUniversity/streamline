#include "problem.hpp"

#include <algorithm>
#include <cmath>

#include "mesh.hpp"

namespace {

Real Coordinate(const MeshBlock& block, const int dir, const int index) {
  const int active_index = index - sim::nghost;
  return block.lower[ArrayIndex(dir)] +
         (static_cast<Real>(active_index) + static_cast<Real>(0.5)) *
             block.dx[ArrayIndex(dir)];
}

}  // namespace

namespace problem {

void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
  block->conserved.Fill(static_cast<Real>(0.0));
  const int k_begin = (sim::ndim >= 3) ? sim::nghost : 0;
  const int k_end = (sim::ndim >= 3) ? sim::nghost + ::block::nx3 : 1;
  const int j_begin = (sim::ndim >= 2) ? sim::nghost : 0;
  const int j_end = (sim::ndim >= 2) ? sim::nghost + ::block::nx2 : 1;
  const int i_begin = sim::nghost;
  const int i_end = sim::nghost + ::block::nx1;

  for (int k = k_begin; k < k_end; ++k) {
    for (int j = j_begin; j < j_end; ++j) {
      for (int i = i_begin; i < i_end; ++i) {
        HydroState primitive{};
        primitive[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
        primitive[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1.0);
        primitive[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(0.0);
        if constexpr (sim::ndim >= 2) {
          primitive[ArrayIndex(hydro_index::iv2)] = static_cast<Real>(0.0);
        }
        if constexpr (sim::ndim >= 3) {
          primitive[ArrayIndex(hydro_index::iv3)] = static_cast<Real>(0.0);
        }

        const Real x = Coordinate(*block, 0, i);
        const Real y = (sim::ndim >= 2) ? Coordinate(*block, 1, j) : static_cast<Real>(0.0);
        const Real z = (sim::ndim >= 3) ? Coordinate(*block, 2, k) : static_cast<Real>(0.0);

        switch (config.problem) {
          case ProblemKind::sod:
            if (x < static_cast<Real>(0.5) * (config.x1min + config.x1max)) {
              primitive[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
              primitive[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1.0);
            } else {
              primitive[ArrayIndex(hydro_index::idn)] = static_cast<Real>(0.125);
              primitive[ArrayIndex(hydro_index::ien)] = static_cast<Real>(0.1);
            }
            break;
          case ProblemKind::kelvin_helmholtz:
            primitive[ArrayIndex(hydro_index::idn)] =
                (std::abs(y - static_cast<Real>(0.5) * (config.x2min + config.x2max)) <
                 static_cast<Real>(0.25) * (config.x2max - config.x2min))
                    ? static_cast<Real>(2.0)
                    : static_cast<Real>(1.0);
            primitive[ArrayIndex(hydro_index::iv1)] =
                (primitive[ArrayIndex(hydro_index::idn)] > static_cast<Real>(1.5))
                    ? static_cast<Real>(0.5)
                    : static_cast<Real>(-0.5);
            if constexpr (sim::ndim >= 2) {
              primitive[ArrayIndex(hydro_index::iv2)] =
                  static_cast<Real>(0.01) *
                  std::sin(static_cast<Real>(12.566370614359172) * x);
            }
            primitive[ArrayIndex(hydro_index::ien)] = static_cast<Real>(2.5);
            break;
          case ProblemKind::blast: {
            const Real cx = static_cast<Real>(0.5) * (config.x1min + config.x1max);
            const Real cy = static_cast<Real>(0.5) * (config.x2min + config.x2max);
            const Real cz = static_cast<Real>(0.5) * (config.x3min + config.x3max);
            const Real r2 =
                (x - cx) * (x - cx) + (y - cy) * (y - cy) + (z - cz) * (z - cz);
            primitive[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
            primitive[ArrayIndex(hydro_index::ien)] =
                (r2 < static_cast<Real>(0.01)) ? static_cast<Real>(10.0) : static_cast<Real>(0.1);
            break;
          }
          case ProblemKind::uniform:
            primitive[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
            primitive[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(0.1);
            if constexpr (sim::ndim >= 2) {
              primitive[ArrayIndex(hydro_index::iv2)] = static_cast<Real>(0.05);
            }
            if constexpr (sim::ndim >= 3) {
              primitive[ArrayIndex(hydro_index::iv3)] = static_cast<Real>(-0.02);
            }
            primitive[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1.0);
            break;
        }

        const HydroState conserved = hydro::PrimitiveToConserved(primitive);
        for (int n = 0; n < sim::nvar; ++n) {
          block->conserved(n, k, j, i) = conserved[ArrayIndex(n)];
        }
      }
    }
  }
}

}  // namespace problem
