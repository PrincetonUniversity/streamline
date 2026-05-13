/**
 * @file flux_llf.cpp
 * @brief LLF interface-flux implementation selected at build time.
 */

#include <algorithm>
#include <cmath>

#include "decs.hpp"
#include "flux/flux.hpp"
#include "hydro.hpp"

namespace {

  HydroState LlfFlux(const HydroState& left_primitive, const HydroState& right_primitive,
                     const int dir) {
    const HydroState left_conserved = hydro::PrimitiveToConserved(left_primitive);
    const HydroState right_conserved = hydro::PrimitiveToConserved(right_primitive);
    const HydroState flux_left =
        hydro::flux::FluxFromPrimitive(left_primitive, left_conserved, dir);
    const HydroState flux_right =
        hydro::flux::FluxFromPrimitive(right_primitive, right_conserved, dir);

    const int ivn = hydro_index::VelocityIndex(dir);
    const Real c_l = std::sqrt(eos::gamma * left_primitive[ArrayIndex(hydro_index::ien)] /
                               left_primitive[ArrayIndex(hydro_index::idn)]);
    const Real c_r =
        std::sqrt(eos::gamma * right_primitive[ArrayIndex(hydro_index::ien)] /
                  right_primitive[ArrayIndex(hydro_index::idn)]);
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
