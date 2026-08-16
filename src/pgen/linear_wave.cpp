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
                                       const Real y, const Real z,
                                       HydroState* primitive) {
      Real coordinate = x;
      Real lower = config.x1min;
      Real upper = config.x1max;
      if (problem_config::axis == 1) {
        coordinate = y;
        lower = config.x2min;
        upper = config.x2max;
      } else if (problem_config::axis == 2) {
        coordinate = z;
        lower = config.x3min;
        upper = config.x3max;
      }
      const Real phase = two_pi * (coordinate - lower) / (upper - lower);
      const Real perturbation = amplitude * std::sin(phase);
      (*primitive)[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0) + perturbation;
      (*primitive)[ArrayIndex(hydro_index::MomentumIndex(problem_config::axis))] =
          sound_speed * perturbation;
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
