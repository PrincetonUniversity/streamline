#include "../problem.hpp"

namespace problem {

const char* Name() { return "carbuncle"; }

void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
  const Real shock_position = config.x1min + static_cast<Real>(0.25) * (config.x1max - config.x1min);
  const Real y_mid = static_cast<Real>(0.5) * (config.x2min + config.x2max);
  const Real y_width = static_cast<Real>(0.05) * (config.x2max - config.x2min);

  detail::InitializeCells(block, [&](const int, const int, const int, const Real x, const Real y,
                                     const Real, HydroState* primitive) {
    if (x < shock_position) {
      (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(3.0);
      (*primitive)[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(4.0);
      (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(3.0);
    } else {
      (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
      (*primitive)[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(0.0);
      (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1.0);
    }

    if (x >= shock_position && x < shock_position + static_cast<Real>(0.5) * block->dx[0] &&
        std::abs(y - y_mid) < y_width) {
      (*primitive)[ArrayIndex(hydro_index::ien)] *= static_cast<Real>(1.01);
    }
  });
}

}  // namespace problem
