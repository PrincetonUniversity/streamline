/**
 * @file blast_wave.cpp
 * @brief One-dimensional blast-wave tube initial conditions.
 */

#include "../boundary.hpp"
#include "../decs.hpp"
#include "../hydro.hpp"
#include "../mesh.hpp"
#include "../problem.hpp"

namespace problem {

  /** @brief Return the identifier for the blast-wave tube problem. */
  const char* Name() { return "blast_wave"; }

  /**
   * @brief Initialize a three-state one-dimensional blast-wave tube.
   * @param config Global simulation configuration.
   * @param block Block whose active cells are initialized.
   */
  void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
    const Real left_edge =
        config.x1min + (static_cast<Real>(0.1) * (config.x1max - config.x1min));
    const Real right_edge =
        config.x1min + (static_cast<Real>(0.9) * (config.x1max - config.x1min));

    detail::InitializeCells(block, [&](const int, const int, const int, const Real x,
                                       const Real, const Real, HydroState* primitive) {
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
