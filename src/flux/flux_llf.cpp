/**
 * @file flux_llf.cpp
 * @brief LLF interface-flux implementation selected at build time.
 */

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "decs.hpp"
#include "flux/flux.hpp"
#include "hydro.hpp"

namespace {

  [[nodiscard]] Real CheckedSoundSpeed(const Real density, const Real pressure) {
    if (!std::isfinite(density) || density <= static_cast<Real>(0.0)) {
      throw std::runtime_error("LLF flux requires positive finite density");
    }
    if (!std::isfinite(pressure) || pressure < static_cast<Real>(0.0)) {
      throw std::runtime_error("LLF flux requires finite non-negative pressure");
    }
    return std::sqrt(eos::gamma * pressure / density);
  }

  HydroState LlfFlux(const HydroState& left_primitive, const HydroState& right_primitive,
                     const int dir) {
    const HydroState left_conserved = hydro::PrimitiveToConserved(left_primitive);
    const HydroState right_conserved = hydro::PrimitiveToConserved(right_primitive);
    const HydroState flux_left =
        hydro::flux::FluxFromPrimitive(left_primitive, left_conserved, dir);
    const HydroState flux_right =
        hydro::flux::FluxFromPrimitive(right_primitive, right_conserved, dir);

    const int ivn = hydro_index::VelocityIndex(dir);
    const Real c_l = CheckedSoundSpeed(left_primitive[ArrayIndex(hydro_index::idn)],
                                       left_primitive[ArrayIndex(hydro_index::ien)]);
    const Real c_r = CheckedSoundSpeed(right_primitive[ArrayIndex(hydro_index::idn)],
                                       right_primitive[ArrayIndex(hydro_index::ien)]);
    const Real alpha = std::max(std::abs(left_primitive[ArrayIndex(ivn)]) + c_l,
                                std::abs(right_primitive[ArrayIndex(ivn)]) + c_r);

    HydroState flux{};
    for (int n = 0; n < sim::nvar; ++n) {
      flux[ArrayIndex(n)] =
          static_cast<Real>(0.5) *
          (flux_left[ArrayIndex(n)] + flux_right[ArrayIndex(n)] -
           (alpha * (right_conserved[ArrayIndex(n)] - left_conserved[ArrayIndex(n)])));
    }
    return flux;
  }

}  // namespace

namespace hydro {

  const char* FluxName() { return "llf"; }

  HydroState InterfaceFlux(const HydroState& left, const HydroState& right,
                           const int dir) {
    return LlfFlux(left, right, dir);
  }

}  // namespace hydro
