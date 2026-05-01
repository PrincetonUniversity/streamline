#include "../problem.hpp"

namespace problem {

const char* Name() { return "sod"; }

void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
  const Real midpoint = static_cast<Real>(0.5) * (config.x1min + config.x1max);
  detail::InitializeCells(block, [&](const int, const int, const int, const Real x, const Real,
                                     const Real, HydroState* primitive) {
    if (x < midpoint) {
      (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
      (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1.0);
    } else {
      (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(0.125);
      (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(0.1);
    }
  });
}

}  // namespace problem
