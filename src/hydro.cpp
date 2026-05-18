/**
 * @file hydro.cpp
 * @brief Hydrodynamic reconstruction, Riemann solver, and update implementation.
 */

#include "hydro.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

#include "decs.hpp"
#include "flux/flux.hpp"
#include "stream_macros.hpp"

namespace {

  /**
   * @brief Apply the minmod limiter to two candidate slopes.
   * @param a First slope estimate.
   * @param b Second slope estimate.
   * @return Limited slope with total-variation-diminishing behavior.
   */
  [[nodiscard]] STREAM_FORCEINLINE Real Minmod(const Real a, const Real b) {
    if (a * b <= static_cast<Real>(0.0)) {
      return static_cast<Real>(0.0);
    }
    if (std::abs(a) < std::abs(b)) {
      return a;
    }
    return b;
  }

  /**
   * @brief Compute the monotonized-central slope for one stencil.
   * @param wm1 Primitive value one cell below the center.
   * @param w0 Primitive value in the center cell.
   * @param wp1 Primitive value one cell above the center.
   * @return Limited slope used for piecewise-linear reconstruction.
   */
  [[nodiscard]] STREAM_FORCEINLINE Real McSlope(const Real wm1, const Real w0,
                                                const Real wp1) {
    return Minmod(
        static_cast<Real>(0.5) * (wp1 - wm1),
        Minmod(static_cast<Real>(2.0) * (w0 - wm1), static_cast<Real>(2.0) * (wp1 - w0)));
  }

  /**
   * @brief Compute directional face fluxes using a supplied write callback.
   * @tparam FluxWriter Callable receiving face indices and the computed flux state.
   * @param conserved Conserved state view including ghost zones.
   * @param dir Coordinate direction normal to the faces.
   * @param write_flux Callback that stores each computed interface flux.
   */
  template <typename FluxWriter>
  void ComputeFluxDirection(const ConstStateView& conserved, const int dir,
                            FluxWriter write_flux) {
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
            write_flux(k, j, i_face, hydro::InterfaceFlux(left, right, dir));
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
            write_flux(k, j_face, i, hydro::InterfaceFlux(left, right, dir));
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
            write_flux(k_face, j, i, hydro::InterfaceFlux(left, right, dir));
          }
        }
      }
    }
  }

}  // namespace

namespace hydro {

  namespace {

    [[nodiscard]] Real CheckedSoundSpeed(const HydroState& primitive) {
      const Real density = primitive[ArrayIndex(hydro_index::idn)];
      const Real pressure = primitive[ArrayIndex(hydro_index::ien)];
      if (!std::isfinite(density) || density <= static_cast<Real>(0.0)) {
        throw std::runtime_error("sound speed requires positive finite density");
      }
      if (!std::isfinite(pressure) || pressure < static_cast<Real>(0.0)) {
        throw std::runtime_error("sound speed requires finite non-negative pressure");
      }
      return std::sqrt(eos::gamma * pressure / density);
    }

  }  // namespace

  /** @brief Convert primitive variables to conserved variables with floor enforcement. */
  HydroState PrimitiveToConserved(const HydroState& primitive) {
    HydroState conserved{};
    const Real density =
        std::max(primitive[ArrayIndex(hydro_index::idn)], sim::density_floor);
    Real kinetic = static_cast<Real>(0.0);

    conserved[ArrayIndex(hydro_index::idn)] = density;
    for (int dir = 0; dir < sim::ndim; ++dir) {
      const int velocity = hydro_index::VelocityIndex(dir);
      const int momentum = hydro_index::MomentumIndex(dir);
      conserved[ArrayIndex(momentum)] = density * primitive[ArrayIndex(velocity)];
      kinetic += static_cast<Real>(0.5) * density * primitive[ArrayIndex(velocity)] *
                 primitive[ArrayIndex(velocity)];
    }

    const Real pressure =
        std::max(primitive[ArrayIndex(hydro_index::ien)], sim::pressure_floor);
    conserved[ArrayIndex(hydro_index::ien)] = (pressure * eos::inv_gm1) + kinetic;
    return conserved;
  }

  /** @brief Convert conserved variables to primitive variables with floor enforcement. */
  HydroState ConservedToPrimitive(const HydroState& conserved) {
    HydroState primitive{};
    const Real conserved_density = conserved[ArrayIndex(hydro_index::idn)];
    if (!std::isfinite(conserved_density)) {
      throw std::runtime_error("conserved density must be finite");
    }
    const Real density = std::max(conserved_density, sim::density_floor);
    Real kinetic = static_cast<Real>(0.0);

    primitive[ArrayIndex(hydro_index::idn)] = density;
    for (int dir = 0; dir < sim::ndim; ++dir) {
      const int velocity = hydro_index::VelocityIndex(dir);
      const int momentum = hydro_index::MomentumIndex(dir);
      primitive[ArrayIndex(velocity)] = conserved[ArrayIndex(momentum)] / density;
      kinetic += static_cast<Real>(0.5) * density * primitive[ArrayIndex(velocity)] *
                 primitive[ArrayIndex(velocity)];
    }
    if (!std::isfinite(kinetic)) {
      throw std::runtime_error("conserved state produced non-finite kinetic energy");
    }

    const Real total_energy = conserved[ArrayIndex(hydro_index::ien)];
    const Real internal_energy = total_energy - kinetic;
    if (!std::isfinite(total_energy) || !std::isfinite(internal_energy)) {
      throw std::runtime_error("conserved state produced non-finite internal energy");
    }
    if (internal_energy < static_cast<Real>(0.0)) {
      throw std::runtime_error("conserved state has negative internal energy");
    }

    primitive[ArrayIndex(hydro_index::ien)] =
        std::max(internal_energy * eos::gm1, sim::pressure_floor);
    return primitive;
  }

  /** @brief Recover primitive pressure from a conserved state. */
  Real PressureFromConserved(const HydroState& conserved) {
    return ConservedToPrimitive(conserved)[ArrayIndex(hydro_index::ien)];
  }

  namespace flux {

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

  }  // namespace flux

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
  void ReconstructFaces(const ConstStateView& primitive, const int dir, const int k,
                        const int j, const int i_face, HydroState* left,
                        HydroState* right) {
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

      Real left_slope = static_cast<Real>(0.0);
      Real right_slope = static_cast<Real>(0.0);
      if (dir == 0) {
        left_slope = McSlope(primitive(n, left_k, left_j, left_i - 1),
                             primitive(n, left_k, left_j, left_i),
                             primitive(n, left_k, left_j, left_i + 1));
        right_slope = McSlope(primitive(n, right_k, right_j, right_i - 1),
                              primitive(n, right_k, right_j, right_i),
                              primitive(n, right_k, right_j, right_i + 1));
      } else if (dir == 1) {
        left_slope = McSlope(primitive(n, left_k, left_j - 1, left_i),
                             primitive(n, left_k, left_j, left_i),
                             primitive(n, left_k, left_j + 1, left_i));
        right_slope = McSlope(primitive(n, right_k, right_j - 1, right_i),
                              primitive(n, right_k, right_j, right_i),
                              primitive(n, right_k, right_j + 1, right_i));
      } else {
        left_slope = McSlope(primitive(n, left_k - 1, left_j, left_i),
                             primitive(n, left_k, left_j, left_i),
                             primitive(n, left_k + 1, left_j, left_i));
        right_slope = McSlope(primitive(n, right_k - 1, right_j, right_i),
                              primitive(n, right_k, right_j, right_i),
                              primitive(n, right_k + 1, right_j, right_i));
      }

      (*left)[ArrayIndex(n)] =
          primitive(n, left_k, left_j, left_i) + (static_cast<Real>(0.5) * left_slope);
      (*right)[ArrayIndex(n)] = primitive(n, right_k, right_j, right_i) -
                                (static_cast<Real>(0.5) * right_slope);
    }

    if (!std::isfinite((*left)[ArrayIndex(hydro_index::idn)]) ||
        !std::isfinite((*right)[ArrayIndex(hydro_index::idn)])) {
      throw std::runtime_error("reconstruction produced non-finite density");
    }
    if (!std::isfinite((*left)[ArrayIndex(hydro_index::ien)]) ||
        !std::isfinite((*right)[ArrayIndex(hydro_index::ien)])) {
      throw std::runtime_error("reconstruction produced non-finite pressure");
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
    ComputeFluxDirection(conserved, 0,
                         [&](const int k, const int j, const int i_face,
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
      (void)flux;
      return;
    }
    ComputeFluxDirection(conserved, 1,
                         [&](const int k, const int j_face, const int i,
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
      (void)flux;
      return;
    }
    ComputeFluxDirection(conserved, 2,
                         [&](const int k_face, const int j, const int i,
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
  void UpdateConserved(const ConstStateView& conserved,
                       const std::array<ConstStateView, 3>& fluxes,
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
          const Real sound_speed = CheckedSoundSpeed(primitive);
          Real inv_dt =
              (std::abs(primitive[ArrayIndex(hydro_index::iv1)]) + sound_speed) / dx[0];
          if constexpr (sim::ndim >= 2) {
            inv_dt +=
                (std::abs(primitive[ArrayIndex(hydro_index::iv2)]) + sound_speed) / dx[1];
          }
          if constexpr (sim::ndim >= 3) {
            inv_dt +=
                (std::abs(primitive[ArrayIndex(hydro_index::iv3)]) + sound_speed) / dx[2];
          }
          if (inv_dt > static_cast<Real>(0.0)) {
            min_dt = std::min(min_dt, static_cast<Real>(1.0) / inv_dt);
          }
        }
      }
    }
    if (!std::isfinite(min_dt)) {
      throw std::runtime_error("failed to estimate a finite timestep");
    }
    return min_dt;
  }

}  // namespace hydro
