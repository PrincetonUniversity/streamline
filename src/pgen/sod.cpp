/**
 * @file sod.cpp
 * @brief Sod shock-tube initial conditions.
 */

#include "../boundary.hpp"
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
    Real midpoint = static_cast<Real>(0.5) * (config.x1min + config.x1max);
    if (problem_config::axis == 1) {
      midpoint = static_cast<Real>(0.5) * (config.x2min + config.x2max);
    } else if (problem_config::axis == 2) {
      midpoint = static_cast<Real>(0.5) * (config.x3min + config.x3max);
    }
    detail::InitializeCells(
        block, [&](const int, const int, const int, const Real x, const Real y,
                   const Real z, HydroState* primitive) {
          Real coordinate = x;
          if (problem_config::axis == 1) {
            coordinate = y;
          } else if (problem_config::axis == 2) {
            coordinate = z;
          }
          if (coordinate < midpoint) {
            (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
            (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1.0);
          } else {
            (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(0.125);
            (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(0.1);
          }
        });
  }

  bool FillBoundary(const SimulationConfig& config, MeshBlock* block, const Face face,
                    const BoundaryType type, const Real time) {
    (void)config;
    (void)block;
    (void)face;
    (void)type;
    (void)time;
    return false;
  }

}  // namespace problem
