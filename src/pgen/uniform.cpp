/**
 * @file uniform.cpp
 * @brief Uniform-flow initial conditions.
 */

#include "../decs.hpp"
#include "../hydro.hpp"
#include "../mesh.hpp"
#include "../problem.hpp"

namespace problem {

  /** @brief Return the identifier for the uniform-flow problem. */
  const char* Name() { return "uniform"; }

  /**
   * @brief Initialize a spatially uniform primitive state across the block.
   * @param config Global simulation configuration.
   * @param block Block whose active cells are initialized.
   */
  void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
    (void)config;
    detail::InitializeCells(block, [&](const int, const int, const int, const Real,
                                       const Real, const Real, HydroState* primitive) {
      (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
      (*primitive)[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(0.1);
      if constexpr (sim::ndim >= 2) {
        (*primitive)[ArrayIndex(hydro_index::iv2)] = static_cast<Real>(0.05);
      }
      if constexpr (sim::ndim >= 3) {
        (*primitive)[ArrayIndex(hydro_index::iv3)] = static_cast<Real>(-0.02);
      }
      (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1.0);
    });
  }

}  // namespace problem
