/**
 * @file sod.cpp
 * @brief Sod shock-tube initial conditions.
 */

#include "../decs.hpp"
#include "../hydro.hpp"
#include "../mesh.hpp"
#include "../problem.hpp"

namespace problem {

  /** @brief Return the identifier for the Sod shock-tube problem. */
  const char* Name() { return "sod"; }

  /**
   * @brief Initialize a left/right Riemann problem split at the domain midpoint.
   * @param config Global simulation configuration.
   * @param block Block whose active cells are initialized.
   */
  void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
    const Real midpoint = static_cast<Real>(0.5) * (config.x1min + config.x1max);
    detail::InitializeCells(block, [&](const int, const int, const int, const Real x,
                                       const Real, const Real, HydroState* primitive) {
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
