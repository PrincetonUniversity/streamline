#include "../problem.hpp"

namespace problem {

const char* Name() { return "blast_wave"; }

void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
  const Real left_edge = config.x1min + static_cast<Real>(0.1) * (config.x1max - config.x1min);
  const Real right_edge = config.x1min + static_cast<Real>(0.9) * (config.x1max - config.x1min);

  detail::InitializeCells(block, [&](const int, const int, const int, const Real x, const Real,
                                     const Real, HydroState* primitive) {
    (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
    if (x < left_edge) {
      (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1000.0);
    } else if (x > right_edge) {
      (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(100.0);
    } else {
      (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(0.01);
    }
  });
}

}  // namespace problem
