/**
 * @file flux_hllc.cpp
 * @brief HLLC interface-flux implementation selected at build time.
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
      throw std::runtime_error("HLLC flux requires positive finite density");
    }
    if (!std::isfinite(pressure) || pressure < static_cast<Real>(0.0)) {
      throw std::runtime_error("HLLC flux requires finite non-negative pressure");
    }
    return std::sqrt(eos::gamma * pressure / density);
  }

  [[nodiscard]] HydroState HllcFlux(const HydroState& left_primitive,
                                    const HydroState& right_primitive, const int dir) {
    const HydroState left_conserved = hydro::PrimitiveToConserved(left_primitive);
    const HydroState right_conserved = hydro::PrimitiveToConserved(right_primitive);
    const HydroState flux_left =
        hydro::flux::FluxFromPrimitive(left_primitive, left_conserved, dir);
    const HydroState flux_right =
        hydro::flux::FluxFromPrimitive(right_primitive, right_conserved, dir);

    const int ivn = hydro_index::VelocityIndex(dir);
    const Real rho_l = left_primitive[ArrayIndex(hydro_index::idn)];
    const Real rho_r = right_primitive[ArrayIndex(hydro_index::idn)];
    const Real p_l = left_primitive[ArrayIndex(hydro_index::ien)];
    const Real p_r = right_primitive[ArrayIndex(hydro_index::ien)];
    const Real u_l = left_primitive[ArrayIndex(ivn)];
    const Real u_r = right_primitive[ArrayIndex(ivn)];
    const Real c_l = CheckedSoundSpeed(rho_l, p_l);
    const Real c_r = CheckedSoundSpeed(rho_r, p_r);
    const Real s_l = std::min(u_l - c_l, u_r - c_r);
    const Real s_r = std::max(u_l + c_l, u_r + c_r);

    if (s_l >= static_cast<Real>(0.0)) {
      return flux_left;
    }
    if (s_r <= static_cast<Real>(0.0)) {
      return flux_right;
    }

    const Real denominator = (rho_l * (s_l - u_l)) - (rho_r * (s_r - u_r));
    if (denominator == static_cast<Real>(0.0) || !std::isfinite(denominator)) {
      throw std::runtime_error("HLLC contact-wave denominator is zero or non-finite");
    }
    const Real s_m =
        (p_r - p_l + (rho_l * u_l * (s_l - u_l)) - (rho_r * u_r * (s_r - u_r))) /
        denominator;

    auto star_state = [&](const HydroState& primitive, const HydroState& conserved,
                          const Real wave_speed) {
      HydroState star{};
      const Real rho = primitive[ArrayIndex(hydro_index::idn)];
      const Real pressure = primitive[ArrayIndex(hydro_index::ien)];
      const Real velocity = primitive[ArrayIndex(ivn)];
      const Real factor = rho * (wave_speed - velocity) / (wave_speed - s_m);

      star[ArrayIndex(hydro_index::idn)] = factor;
      for (int d = 0; d < sim::ndim; ++d) {
        const int momentum = hydro_index::MomentumIndex(d);
        const Real component =
            (d == dir) ? s_m : primitive[ArrayIndex(hydro_index::VelocityIndex(d))];
        star[ArrayIndex(momentum)] = factor * component;
      }

      const Real energy = conserved[ArrayIndex(hydro_index::ien)];
      star[ArrayIndex(hydro_index::ien)] =
          factor *
          ((energy / rho) +
           ((s_m - velocity) * (s_m + (pressure / (rho * (wave_speed - velocity))))));
      return star;
    };

    const HydroState left_star = star_state(left_primitive, left_conserved, s_l);
    const HydroState right_star = star_state(right_primitive, right_conserved, s_r);
    HydroState flux{};

    if (s_m >= static_cast<Real>(0.0)) {
      for (int n = 0; n < sim::nvar; ++n) {
        flux[ArrayIndex(n)] =
            flux_left[ArrayIndex(n)] +
            (s_l * (left_star[ArrayIndex(n)] - left_conserved[ArrayIndex(n)]));
      }
    } else {
      for (int n = 0; n < sim::nvar; ++n) {
        flux[ArrayIndex(n)] =
            flux_right[ArrayIndex(n)] +
            (s_r * (right_star[ArrayIndex(n)] - right_conserved[ArrayIndex(n)]));
      }
    }

    return flux;
  }

}  // namespace

namespace hydro {

  const char* FluxName() { return "hllc"; }

  HydroState InterfaceFlux(const HydroState& left, const HydroState& right,
                           const int dir) {
    return HllcFlux(left, right, dir);
  }

}  // namespace hydro
