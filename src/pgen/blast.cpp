/**
 * @file blast.cpp
 * @brief Spherical blast-wave initial conditions.
 */

#include "../boundary.hpp"
#include "../decs.hpp"
#include "../hydro.hpp"
#include "../mesh.hpp"
#include "../problem.hpp"

namespace problem {

  /** @brief Return the identifier for the spherical blast problem. */
  const char* Name() { return "blast"; }

  /**
   * @brief Initialize a high-pressure sphere in a uniform ambient medium.
   * @param config Global simulation configuration.
   * @param block Block whose active cells are initialized.
   */
  void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
    const Real cx = static_cast<Real>(0.5) * (config.x1min + config.x1max);
    detail::InitializeCells(
        block, [&](const int, const int, const int, const Real x, const Real y,
                   const Real z, HydroState* primitive) {
          Real r2 = (x - cx) * (x - cx);
          if constexpr (sim::ndim >= 2) {
            const Real cy = static_cast<Real>(0.5) * (config.x2min + config.x2max);
            r2 += (y - cy) * (y - cy);
          }
          if constexpr (sim::ndim >= 3) {
            const Real cz = static_cast<Real>(0.5) * (config.x3min + config.x3max);
            r2 += (z - cz) * (z - cz);
          }
          (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
          (*primitive)[ArrayIndex(hydro_index::ien)] = (r2 < static_cast<Real>(0.01))
                                                           ? static_cast<Real>(10.0)
                                                           : static_cast<Real>(0.1);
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
