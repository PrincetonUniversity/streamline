/**
 * @file kelvin_helmholtz.cpp
 * @brief Kelvin-Helmholtz shear-layer initial conditions.
 */

#include <cmath>

#include "../decs.hpp"
#include "../hydro.hpp"
#include "../mesh.hpp"
#include "../problem.hpp"

namespace problem {

  /** @brief Return the identifier for the Kelvin-Helmholtz problem. */
  const char* Name() { return "kelvin_helmholtz"; }

  /**
   * @brief Initialize a density-stratified shear layer with a sinusoidal perturbation.
   * @param config Global simulation configuration.
   * @param block Block whose active cells are initialized.
   */
  void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
    const Real y_mid = static_cast<Real>(0.5) * (config.x2min + config.x2max);
    const Real y_half_width = static_cast<Real>(0.25) * (config.x2max - config.x2min);
    detail::InitializeCells(block, [&](const int, const int, const int, const Real x,
                                       const Real y, const Real, HydroState* primitive) {
      if (std::abs(y - y_mid) < y_half_width) {
        (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(2.0);
      } else {
        (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
      }
      if ((*primitive)[ArrayIndex(hydro_index::idn)] > static_cast<Real>(1.5)) {
        (*primitive)[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(0.5);
      } else {
        (*primitive)[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(-0.5);
      }
      if constexpr (sim::ndim >= 2) {
        (*primitive)[ArrayIndex(hydro_index::iv2)] =
            static_cast<Real>(0.01) * std::sin(static_cast<Real>(12.566370614359172) * x);
      }
      (*primitive)[ArrayIndex(hydro_index::ien)] = static_cast<Real>(2.5);
    });
  }

}  // namespace problem
