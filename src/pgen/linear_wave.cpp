/**
 * @file linear_wave.cpp
 * @brief Small-amplitude acoustic wave initial conditions.
 */

#include <cmath>

#include "../boundary.hpp"
#include "../decs.hpp"
#include "../hydro.hpp"
#include "../mesh.hpp"
#include "../problem.hpp"

namespace problem {

  /** @brief Return the identifier for the linear-wave problem. */
  const char* Name() { return "linear_wave"; }

  /**
   * @brief Initialize a sinusoidal acoustic perturbation along `x1`.
   * @param config Global simulation configuration.
   * @param block Block whose active cells are initialized.
   */
  void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
    constexpr Real amplitude = static_cast<Real>(1.0e-4);
    constexpr Real two_pi = static_cast<Real>(6.2831853071795864769);
    constexpr Real sound_speed = static_cast<Real>(1.2909944487358056);

    detail::InitializeCells(block, [&](const int, const int, const int, const Real x,
                                       const Real, const Real, HydroState* primitive) {
      const Real phase = two_pi * (x - config.x1min) / (config.x1max - config.x1min);
      const Real perturbation = amplitude * std::sin(phase);
      (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0) + perturbation;
      (*primitive)[ArrayIndex(hydro_index::iv1)] = sound_speed * perturbation;
      (*primitive)[ArrayIndex(hydro_index::ien)] =
          static_cast<Real>(1.0) + (eos::gamma * perturbation);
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
