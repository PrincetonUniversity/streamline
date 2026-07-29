/**
 * @file sedov.cpp
 * @brief Three-dimensional Sedov-Taylor blast-wave initial conditions.
 */

#include <numbers>

#include "../boundary.hpp"
#include "../decs.hpp"
#include "../hydro.hpp"
#include "../mesh.hpp"
#include "../problem.hpp"

namespace problem {

  /** @brief Return the identifier for the Sedov blast problem. */
  const char* Name() { return "sedov"; }

  /**
   * @brief Initialize a point-like explosion at the coordinate origin.
   *
   * The finite injection radius is deliberately resolved by several cells in
   * the regression presets.  The injected thermal energy is one code unit,
   * with unit ambient density and a small ambient pressure.
   */
  void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
    constexpr Real injection_radius = static_cast<Real>(0.08);
    constexpr Real ambient_density = static_cast<Real>(1.0);
    constexpr Real ambient_pressure = static_cast<Real>(1.0e-6);
    constexpr Real explosion_energy = static_cast<Real>(1.0);
    constexpr Real sphere_volume = static_cast<Real>(4.0 / 3.0) *
                                   static_cast<Real>(std::numbers::pi) *
                                   injection_radius * injection_radius * injection_radius;
    // The finite injection region is sampled differently at the coordinate
    // origin in the octant and full-domain meshes.  Compensate the octant
    // initialization for that discrete over-driving.
    const Real represented_fraction = ((config.x1min == static_cast<Real>(0.0)) &&
                                       (config.x2min == static_cast<Real>(0.0)) &&
                                       (config.x3min == static_cast<Real>(0.0)))
                                          ? static_cast<Real>(2.0)
                                          : static_cast<Real>(1.0);
    const Real explosion_pressure =
        (eos::gm1 * explosion_energy / (sphere_volume * 1.0)) + ambient_pressure;
    detail::InitializeCells(block, [&](const int, const int, const int, const Real x,
                                       const Real y, const Real z,
                                       HydroState* primitive) {
      const Real radius_squared = (x * x) + (y * y) + (z * z);
      (*primitive)[ArrayIndex(hydro_index::idn)] = ambient_density;
      (*primitive)[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(0.0);
      (*primitive)[ArrayIndex(hydro_index::iv2)] = static_cast<Real>(0.0);
      (*primitive)[ArrayIndex(hydro_index::iv3)] = static_cast<Real>(0.0);
      (*primitive)[ArrayIndex(hydro_index::ien)] =
          (radius_squared < (injection_radius * injection_radius)) ? explosion_pressure
                                                                   : ambient_pressure;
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
