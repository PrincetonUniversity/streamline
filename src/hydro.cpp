/**
 * @file hydro.cpp
 * @brief Hydrodynamic reconstruction, Riemann solver, and update implementation.
 */

#include "hydro.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

/**
 * @brief Apply the minmod limiter to two candidate slopes.
 * @param a First slope estimate.
 * @param b Second slope estimate.
 * @return Limited slope with total-variation-diminishing behavior.
 */
STREAM_FORCEINLINE Real Minmod(const Real a, const Real b) {
  if (a * b <= static_cast<Real>(0.0)) {
    return static_cast<Real>(0.0);
  }
  return (std::abs(a) < std::abs(b)) ? a : b;
}

/**
 * @brief Compute the monotonized-central slope for one stencil.
 * @param wm1 Primitive value one cell below the center.
 * @param w0 Primitive value in the center cell.
 * @param wp1 Primitive value one cell above the center.
 * @return Limited slope used for piecewise-linear reconstruction.
 */
STREAM_FORCEINLINE Real McSlope(const Real wm1, const Real w0, const Real wp1) {
  return Minmod(static_cast<Real>(0.5) * (wp1 - wm1),
                Minmod(static_cast<Real>(2.0) * (w0 - wm1),
                       static_cast<Real>(2.0) * (wp1 - w0)));
}

/**
 * @brief Compute the physical flux from primitive and conserved variables.
 * @param primitive Primitive state.
 * @param conserved Conserved state corresponding to `primitive`.
 * @param dir Coordinate direction normal to the face.
 * @return Flux vector for the Euler equations in the selected direction.
 */
HydroState FluxFromPrimitive(const HydroState& primitive, const HydroState& conserved,
                             const int dir) {
  HydroState flux{};
  const int ivn = hydro_index::VelocityIndex(dir);
  const int imn = hydro_index::MomentumIndex(dir);
  const Real vn = primitive[ArrayIndex(ivn)];

  flux[ArrayIndex(hydro_index::idn)] = conserved[ArrayIndex(imn)];
  for (int n = 1; n < sim::nvar; ++n) {
    flux[ArrayIndex(n)] = conserved[ArrayIndex(n)] * vn;
  }
  flux[ArrayIndex(imn)] += primitive[ArrayIndex(hydro_index::ien)];
  flux[ArrayIndex(hydro_index::ien)] += primitive[ArrayIndex(hydro_index::ien)] * vn;
  return flux;
}

/**
 * @brief Evaluate the HLLC approximate Riemann flux at one face.
 * @param left_primitive Left reconstructed primitive state.
 * @param right_primitive Right reconstructed primitive state.
 * @param dir Coordinate direction normal to the face.
 * @return Interface flux predicted by the HLLC solver.
 */
HydroState HllcFlux(const HydroState& left_primitive, const HydroState& right_primitive,
                    const int dir) {
  const HydroState left_conserved = hydro::PrimitiveToConserved(left_primitive);
  const HydroState right_conserved = hydro::PrimitiveToConserved(right_primitive);
  const HydroState flux_left = FluxFromPrimitive(left_primitive, left_conserved, dir);
  const HydroState flux_right = FluxFromPrimitive(right_primitive, right_conserved, dir);

  const int ivn = hydro_index::VelocityIndex(dir);
  const int imn = hydro_index::MomentumIndex(dir);
  const Real rho_l = left_primitive[ArrayIndex(hydro_index::idn)];
  const Real rho_r = right_primitive[ArrayIndex(hydro_index::idn)];
  const Real p_l = left_primitive[ArrayIndex(hydro_index::ien)];
  const Real p_r = right_primitive[ArrayIndex(hydro_index::ien)];
  const Real u_l = left_primitive[ArrayIndex(ivn)];
  const Real u_r = right_primitive[ArrayIndex(ivn)];
  const Real c_l = std::sqrt(eos::gamma * p_l / rho_l);
  const Real c_r = std::sqrt(eos::gamma * p_r / rho_r);
  const Real s_l = std::min(u_l - c_l, u_r - c_r);
  const Real s_r = std::max(u_l + c_l, u_r + c_r);

  if (s_l >= static_cast<Real>(0.0)) {
    return flux_left;
  }
  if (s_r <= static_cast<Real>(0.0)) {
    return flux_right;
  }

  const Real s_m =
      (p_r - p_l + rho_l * u_l * (s_l - u_l) - rho_r * u_r * (s_r - u_r)) /
      (rho_l * (s_l - u_l) - rho_r * (s_r - u_r));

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
        factor * ((energy / rho) + (s_m - velocity) *
                                     (s_m + pressure / (rho * (wave_speed - velocity))));
    return star;
  };

  const HydroState left_star = star_state(left_primitive, left_conserved, s_l);
  const HydroState right_star = star_state(right_primitive, right_conserved, s_r);
  HydroState flux{};

  if (s_m >= static_cast<Real>(0.0)) {
    for (int n = 0; n < sim::nvar; ++n) {
      flux[ArrayIndex(n)] =
          flux_left[ArrayIndex(n)] +
          s_l * (left_star[ArrayIndex(n)] - left_conserved[ArrayIndex(n)]);
    }
  } else {
    for (int n = 0; n < sim::nvar; ++n) {
      flux[ArrayIndex(n)] =
          flux_right[ArrayIndex(n)] +
          s_r * (right_star[ArrayIndex(n)] - right_conserved[ArrayIndex(n)]);
    }
  }

  flux[ArrayIndex(imn)] += static_cast<Real>(0.0);
  return flux;
}

/**
 * @brief Evaluate the local Lax-Friedrichs flux at one face.
 * @param left_primitive Left reconstructed primitive state.
 * @param right_primitive Right reconstructed primitive state.
 * @param dir Coordinate direction normal to the face.
 * @return Interface flux predicted by the LLF solver.
 */
HydroState LlfFlux(const HydroState& left_primitive, const HydroState& right_primitive,
                   const int dir) {
  const HydroState left_conserved = hydro::PrimitiveToConserved(left_primitive);
  const HydroState right_conserved = hydro::PrimitiveToConserved(right_primitive);
  const HydroState flux_left = FluxFromPrimitive(left_primitive, left_conserved, dir);
  const HydroState flux_right = FluxFromPrimitive(right_primitive, right_conserved, dir);

  const int ivn = hydro_index::VelocityIndex(dir);
  const Real c_l = std::sqrt(eos::gamma * left_primitive[ArrayIndex(hydro_index::ien)] /
                             left_primitive[ArrayIndex(hydro_index::idn)]);
  const Real c_r = std::sqrt(eos::gamma * right_primitive[ArrayIndex(hydro_index::ien)] /
                             right_primitive[ArrayIndex(hydro_index::idn)]);
  const Real alpha =
      std::max(std::abs(left_primitive[ArrayIndex(ivn)]) + c_l,
               std::abs(right_primitive[ArrayIndex(ivn)]) + c_r);

  HydroState flux{};
  for (int n = 0; n < sim::nvar; ++n) {
    flux[ArrayIndex(n)] = static_cast<Real>(0.5) *
                          (flux_left[ArrayIndex(n)] + flux_right[ArrayIndex(n)] -
                           alpha *
                               (right_conserved[ArrayIndex(n)] - left_conserved[ArrayIndex(n)]));
  }
  return flux;
}

/**
 * @brief Dispatch to the compile-time-selected Riemann solver.
 * @param left Left reconstructed primitive state.
 * @param right Right reconstructed primitive state.
 * @param dir Coordinate direction normal to the face.
 * @return Interface flux for the selected solver.
 */
HydroState InterfaceFlux(const HydroState& left, const HydroState& right, const int dir) {
  if constexpr (flux::solver == flux::hllc) {
    return HllcFlux(left, right, dir);
  } else {
    return LlfFlux(left, right, dir);
  }
}

/**
 * @brief Compute directional face fluxes using a supplied write callback.
 * @tparam FluxWriter Callable receiving face indices and the computed flux state.
 * @param conserved Conserved state view including ghost zones.
 * @param dir Coordinate direction normal to the faces.
 * @param write_flux Callback that stores each computed interface flux.
 */
template <typename FluxWriter>
void ComputeFluxDirection(const ConstStateView& conserved, const int dir, FluxWriter write_flux) {
  StateArray primitive_buffer(
      {sim::nvar, block::total_nx3, block::total_nx2, block::total_nx1});
  StateView primitive = primitive_buffer.View();
  const ConstStateView primitive_const = primitive_buffer.ConstView();

  for (int k = 0; k < block::total_nx3; ++k) {
    for (int j = 0; j < block::total_nx2; ++j) {
      for (int i = 0; i < block::total_nx1; ++i) {
        HydroState state{};
        for (int n = 0; n < sim::nvar; ++n) {
          state[ArrayIndex(n)] = conserved(n, k, j, i);
        }
        const HydroState primitive_state = hydro::ConservedToPrimitive(state);
        for (int n = 0; n < sim::nvar; ++n) {
          primitive(n, k, j, i) = primitive_state[ArrayIndex(n)];
        }
      }
    }
  }

  const int k_begin = (sim::ndim >= 3) ? sim::nghost : 0;
  const int k_end = (sim::ndim >= 3) ? sim::nghost + block::nx3 : 1;
  const int j_begin = (sim::ndim >= 2) ? sim::nghost : 0;
  const int j_end = (sim::ndim >= 2) ? sim::nghost + block::nx2 : 1;
  const int i_begin = sim::nghost;
  const int i_end = sim::nghost + block::nx1;

  if (dir == 0) {
    for (int k = k_begin; k < k_end; ++k) {
      for (int j = j_begin; j < j_end; ++j) {
        for (int i_face = i_begin; i_face <= i_end; ++i_face) {
          HydroState left{};
          HydroState right{};
          hydro::ReconstructFaces(primitive_const, dir, k, j, i_face, &left, &right);
          write_flux(k, j, i_face, InterfaceFlux(left, right, dir));
        }
      }
    }
    return;
  }

  if (dir == 1) {
    for (int k = k_begin; k < k_end; ++k) {
      for (int j_face = j_begin; j_face <= j_end; ++j_face) {
        for (int i = i_begin; i < i_end; ++i) {
          HydroState left{};
          HydroState right{};
          hydro::ReconstructFaces(primitive_const, dir, k, j_face, i, &left, &right);
          write_flux(k, j_face, i, InterfaceFlux(left, right, dir));
        }
      }
    }
    return;
  }

  if constexpr (sim::ndim >= 3) {
    for (int k_face = k_begin; k_face <= k_end; ++k_face) {
      for (int j = j_begin; j < j_end; ++j) {
        for (int i = i_begin; i < i_end; ++i) {
          HydroState left{};
          HydroState right{};
          hydro::ReconstructFaces(primitive_const, dir, k_face, j, i, &left, &right);
          write_flux(k_face, j, i, InterfaceFlux(left, right, dir));
        }
      }
    }
  }
}

}  // namespace

namespace hydro {

/** @brief Convert primitive variables to conserved variables with floor enforcement. */
HydroState PrimitiveToConserved(const HydroState& primitive) {
  HydroState conserved{};
  const Real density = std::max(primitive[ArrayIndex(hydro_index::idn)], sim::density_floor);
  Real kinetic = static_cast<Real>(0.0);

  conserved[ArrayIndex(hydro_index::idn)] = density;
  for (int dir = 0; dir < sim::ndim; ++dir) {
    const int velocity = hydro_index::VelocityIndex(dir);
    const int momentum = hydro_index::MomentumIndex(dir);
    conserved[ArrayIndex(momentum)] = density * primitive[ArrayIndex(velocity)];
    kinetic += static_cast<Real>(0.5) * density * primitive[ArrayIndex(velocity)] *
               primitive[ArrayIndex(velocity)];
  }

  const Real pressure = std::max(primitive[ArrayIndex(hydro_index::ien)], sim::pressure_floor);
  conserved[ArrayIndex(hydro_index::ien)] = pressure * eos::inv_gm1 + kinetic;
  return conserved;
}

/** @brief Convert conserved variables to primitive variables with floor enforcement. */
HydroState ConservedToPrimitive(const HydroState& conserved) {
  HydroState primitive{};
  const Real density = std::max(conserved[ArrayIndex(hydro_index::idn)], sim::density_floor);
  Real kinetic = static_cast<Real>(0.0);

  primitive[ArrayIndex(hydro_index::idn)] = density;
  for (int dir = 0; dir < sim::ndim; ++dir) {
    const int velocity = hydro_index::VelocityIndex(dir);
    const int momentum = hydro_index::MomentumIndex(dir);
    primitive[ArrayIndex(velocity)] = conserved[ArrayIndex(momentum)] / density;
    kinetic += static_cast<Real>(0.5) * density * primitive[ArrayIndex(velocity)] *
               primitive[ArrayIndex(velocity)];
  }

  primitive[ArrayIndex(hydro_index::ien)] = std::max(
      (conserved[ArrayIndex(hydro_index::ien)] - kinetic) * eos::gm1, sim::pressure_floor);
  return primitive;
}

/** @brief Recover primitive pressure from a conserved state. */
Real PressureFromConserved(const HydroState& conserved) {
  return ConservedToPrimitive(conserved)[ArrayIndex(hydro_index::ien)];
}

/** @brief Return the compile-time-selected flux solver name. */
const char* FluxName() {
  if constexpr (flux::solver == flux::hllc) {
    return "hllc";
  } else {
    return "llf";
  }
}

/**
 * @brief Reconstruct left and right face states with the MC limiter.
 * @param primitive Primitive-state view including ghost zones.
 * @param dir Coordinate direction normal to the face.
 * @param k Face or cell index along `x3`.
 * @param j Face or cell index along `x2`.
 * @param i_face Face or cell index along the normal direction.
 * @param left Output left primitive state.
 * @param right Output right primitive state.
 */
void ReconstructFaces(const ConstStateView& primitive, const int dir, const int k, const int j,
                      const int i_face, HydroState* left, HydroState* right) {
  for (int n = 0; n < sim::nvar; ++n) {
    int left_i = i_face - 1;
    int right_i = i_face;
    int left_j = j;
    int right_j = j;
    int left_k = k;
    int right_k = k;

    if (dir == 1) {
      left_j = j - 1;
      right_j = j;
      left_i = i_face;
      right_i = i_face;
    } else if (dir == 2) {
      left_k = k - 1;
      right_k = k;
      left_i = i_face;
      right_i = i_face;
    }

    const Real left_slope = (dir == 0)
                                ? McSlope(primitive(n, left_k, left_j, left_i - 1),
                                          primitive(n, left_k, left_j, left_i),
                                          primitive(n, left_k, left_j, left_i + 1))
                                : (dir == 1)
                                      ? McSlope(primitive(n, left_k, left_j - 1, left_i),
                                                primitive(n, left_k, left_j, left_i),
                                                primitive(n, left_k, left_j + 1, left_i))
                                      : McSlope(primitive(n, left_k - 1, left_j, left_i),
                                                primitive(n, left_k, left_j, left_i),
                                                primitive(n, left_k + 1, left_j, left_i));
    const Real right_slope = (dir == 0)
                                 ? McSlope(primitive(n, right_k, right_j, right_i - 1),
                                           primitive(n, right_k, right_j, right_i),
                                           primitive(n, right_k, right_j, right_i + 1))
                                 : (dir == 1)
                                       ? McSlope(primitive(n, right_k, right_j - 1, right_i),
                                                 primitive(n, right_k, right_j, right_i),
                                                 primitive(n, right_k, right_j + 1, right_i))
                                       : McSlope(primitive(n, right_k - 1, right_j, right_i),
                                                 primitive(n, right_k, right_j, right_i),
                                                 primitive(n, right_k + 1, right_j, right_i));

    (*left)[ArrayIndex(n)] =
        primitive(n, left_k, left_j, left_i) + static_cast<Real>(0.5) * left_slope;
    (*right)[ArrayIndex(n)] =
        primitive(n, right_k, right_j, right_i) - static_cast<Real>(0.5) * right_slope;
  }

  (*left)[ArrayIndex(hydro_index::idn)] =
      std::max((*left)[ArrayIndex(hydro_index::idn)], sim::density_floor);
  (*right)[ArrayIndex(hydro_index::idn)] =
      std::max((*right)[ArrayIndex(hydro_index::idn)], sim::density_floor);
  (*left)[ArrayIndex(hydro_index::ien)] =
      std::max((*left)[ArrayIndex(hydro_index::ien)], sim::pressure_floor);
  (*right)[ArrayIndex(hydro_index::ien)] =
      std::max((*right)[ArrayIndex(hydro_index::ien)], sim::pressure_floor);
}

/**
 * @brief Compute fluxes on all `x1` faces of a block.
 * @param conserved Conserved state including ghost zones.
 * @param flux Output face-centered flux storage.
 */
void ComputeFluxX1(const ConstStateView& conserved, StateView flux) {
  ComputeFluxDirection(conserved, 0, [&](const int k, const int j, const int i_face,
                                         const HydroState& interface_flux) {
    for (int n = 0; n < sim::nvar; ++n) {
      flux(n, k, j, i_face) = interface_flux[ArrayIndex(n)];
    }
  });
}

/**
 * @brief Compute fluxes on all `x2` faces of a block.
 * @param conserved Conserved state including ghost zones.
 * @param flux Output face-centered flux storage.
 */
void ComputeFluxX2(const ConstStateView& conserved, StateView flux) {
  if constexpr (sim::ndim < 2) {
    flux = flux;
    return;
  }
  ComputeFluxDirection(conserved, 1, [&](const int k, const int j_face, const int i,
                                         const HydroState& interface_flux) {
    for (int n = 0; n < sim::nvar; ++n) {
      flux(n, k, j_face, i) = interface_flux[ArrayIndex(n)];
    }
  });
}

/**
 * @brief Compute fluxes on all `x3` faces of a block.
 * @param conserved Conserved state including ghost zones.
 * @param flux Output face-centered flux storage.
 */
void ComputeFluxX3(const ConstStateView& conserved, StateView flux) {
  if constexpr (sim::ndim < 3) {
    flux = flux;
    return;
  }
  ComputeFluxDirection(conserved, 2, [&](const int k_face, const int j, const int i,
                                         const HydroState& interface_flux) {
    for (int n = 0; n < sim::nvar; ++n) {
      flux(n, k_face, j, i) = interface_flux[ArrayIndex(n)];
    }
  });
}

/**
 * @brief Update active conserved zones by subtracting the flux divergence.
 * @param conserved Input conserved state including ghost zones.
 * @param fluxes Directional face flux views ordered as `x1`, `x2`, `x3`.
 * @param dx Cell widths along each direction.
 * @param dt Timestep size.
 * @param updated Output storage for updated active zones.
 */
void UpdateConserved(const ConstStateView& conserved, const std::array<ConstStateView, 3>& fluxes,
                     const std::array<Real, 3>& dx, const Real dt, StateView updated) {
  const int k_begin = (sim::ndim >= 3) ? sim::nghost : 0;
  const int k_end = (sim::ndim >= 3) ? sim::nghost + block::nx3 : 1;
  const int j_begin = (sim::ndim >= 2) ? sim::nghost : 0;
  const int j_end = (sim::ndim >= 2) ? sim::nghost + block::nx2 : 1;
  const int i_begin = sim::nghost;
  const int i_end = sim::nghost + block::nx1;

  for (int n = 0; n < sim::nvar; ++n) {
    for (int k = k_begin; k < k_end; ++k) {
      for (int j = j_begin; j < j_end; ++j) {
        STREAM_SIMD_PRAGMA
        for (int i = i_begin; i < i_end; ++i) {
          Real value = conserved(n, k, j, i);
          value -= (dt / dx[0]) * (fluxes[0](n, k, j, i + 1) - fluxes[0](n, k, j, i));
          if constexpr (sim::ndim >= 2) {
            value -= (dt / dx[1]) * (fluxes[1](n, k, j + 1, i) - fluxes[1](n, k, j, i));
          }
          if constexpr (sim::ndim >= 3) {
            value -= (dt / dx[2]) * (fluxes[2](n, k + 1, j, i) - fluxes[2](n, k, j, i));
          }
          updated(n, k, j, i) = value;
        }
      }
    }
  }
}

/**
 * @brief Estimate the local CFL timestep over all active cells in one block.
 * @param conserved Conserved state including ghost zones.
 * @param dx Cell widths along each direction.
 * @return Minimum stable timestep over the active zones.
 */
Real EstimateDt(const ConstStateView& conserved, const std::array<Real, 3>& dx) {
  const int k_begin = (sim::ndim >= 3) ? sim::nghost : 0;
  const int k_end = (sim::ndim >= 3) ? sim::nghost + block::nx3 : 1;
  const int j_begin = (sim::ndim >= 2) ? sim::nghost : 0;
  const int j_end = (sim::ndim >= 2) ? sim::nghost + block::nx2 : 1;
  const int i_begin = sim::nghost;
  const int i_end = sim::nghost + block::nx1;

  Real min_dt = std::numeric_limits<Real>::max();
  for (int k = k_begin; k < k_end; ++k) {
    for (int j = j_begin; j < j_end; ++j) {
      for (int i = i_begin; i < i_end; ++i) {
        HydroState state{};
        for (int n = 0; n < sim::nvar; ++n) {
          state[ArrayIndex(n)] = conserved(n, k, j, i);
        }
        const HydroState primitive = ConservedToPrimitive(state);
        const Real sound_speed =
            std::sqrt(eos::gamma * primitive[ArrayIndex(hydro_index::ien)] /
                      primitive[ArrayIndex(hydro_index::idn)]);
        Real inv_dt = (std::abs(primitive[ArrayIndex(hydro_index::iv1)]) + sound_speed) / dx[0];
        if constexpr (sim::ndim >= 2) {
          inv_dt +=
              (std::abs(primitive[ArrayIndex(hydro_index::iv2)]) + sound_speed) / dx[1];
        }
        if constexpr (sim::ndim >= 3) {
          inv_dt +=
              (std::abs(primitive[ArrayIndex(hydro_index::iv3)]) + sound_speed) / dx[2];
        }
        min_dt = std::min(min_dt, static_cast<Real>(1.0) / inv_dt);
      }
    }
  }
  return min_dt;
}

}  // namespace hydro
