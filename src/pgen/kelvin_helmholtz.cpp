#include "../problem.hpp"

#include <cmath>

namespace problem {

const char* Name() { return "kelvin_helmholtz"; }

void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
  const Real y_mid = static_cast<Real>(0.5) * (config.x2min + config.x2max);
  const Real y_half_width = static_cast<Real>(0.25) * (config.x2max - config.x2min);
  detail::InitializeCells(block, [&](const int, const int, const int, const Real x, const Real y,
                                     const Real, HydroState* primitive) {
    (*primitive)[ArrayIndex(hydro_index::idn)] =
        (std::abs(y - y_mid) < y_half_width) ? static_cast<Real>(2.0) : static_cast<Real>(1.0);
    (*primitive)[ArrayIndex(hydro_index::iv1)] =
        ((*primitive)[ArrayIndex(hydro_index::idn)] > static_cast<Real>(1.5))
            ? static_cast<Real>(0.5)
            : static_cast<Real>(-0.5);
    if constexpr (sim::ndim >= 2) {
      (*primitive)[ArrayIndex(hydro_index::iv2)] =
          static_cast<Real>(0.01) * std::sin(static_cast<Real>(12.566370614359172) * x);
    }
    (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(2.5);
  });
}

}  // namespace problem
