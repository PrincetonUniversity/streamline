/**
 * @file carbuncle.cpp
 * @brief Planar shock initial conditions with a seeded transverse perturbation.
 */

#include <cmath>

#include "../boundary.hpp"
#include "../decs.hpp"
#include "../hydro.hpp"
#include "../mesh.hpp"
#include "../problem.hpp"

namespace problem {

  /** @brief Return the identifier for the carbuncle instability test. */
  const char* Name() { return "carbuncle"; }

  /**
   * @brief Initialize a strong shock aligned with `x1` and a small pressure perturbation.
   * @param config Global simulation configuration.
   * @param block Block whose active cells are initialized.
   */
  void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
    const Real shock_position =
        config.x1min + (static_cast<Real>(0.25) * (config.x1max - config.x1min));
    const Real y_mid = static_cast<Real>(0.5) * (config.x2min + config.x2max);
    const Real y_width = static_cast<Real>(0.05) * (config.x2max - config.x2min);

    detail::InitializeCells(block, [&](const int, const int, const int, const Real x,
                                       const Real y, const Real, HydroState* primitive) {
      if (x < shock_position) {
        (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(3.0);
        (*primitive)[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(4.0);
        (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(3.0);
      } else {
        (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
        (*primitive)[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(0.0);
        (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1.0);
      }

      // Coordinates are cell centered, so a full-cell interval is required to
      // select the first column on the downstream side of the shock.
      if (x >= shock_position && x < shock_position + block->dx[0] &&
          std::abs(y - y_mid) < y_width) {
        (*primitive)[ArrayIndex(hydro_index::ien)] *= static_cast<Real>(1.01);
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
