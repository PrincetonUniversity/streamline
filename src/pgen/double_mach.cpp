/**
 * @file double_mach.cpp
 * @brief Double Mach reflection benchmark initial and boundary conditions.
 */

#include <cmath>
#include <numbers>

#include "../boundary.hpp"
#include "../decs.hpp"
#include "../hydro.hpp"
#include "../mesh.hpp"
#include "../problem.hpp"

namespace problem {

  namespace {

    constexpr Real kPi = static_cast<Real>(std::numbers::pi);
    constexpr Real kShockAngle = kPi / static_cast<Real>(3.0);
    constexpr Real kTanShockAngle = static_cast<Real>(std::numbers::sqrt3);
    constexpr Real kInvTanShockAngle = static_cast<Real>(1.0) / kTanShockAngle;
    constexpr Real kShockMach = static_cast<Real>(10.0);
    constexpr Real kShockFootX = static_cast<Real>(1.0 / 6.0);
    constexpr Real kShockSpeedX = static_cast<Real>(20.0) / kTanShockAngle;

    HydroState PreShockPrimitive() {
      HydroState primitive = detail::DefaultPrimitive();
      primitive[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.4);
      primitive[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(0.0);
      if constexpr (sim::ndim >= 2) {
        primitive[ArrayIndex(hydro_index::iv2)] = static_cast<Real>(0.0);
      }
      primitive[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1.0);
      return primitive;
    }

    HydroState PostShockPrimitive() {
      HydroState primitive = detail::DefaultPrimitive();
      primitive[ArrayIndex(hydro_index::idn)] = static_cast<Real>(8.0);
      primitive[ArrayIndex(hydro_index::iv1)] =
          static_cast<Real>(8.25) * std::sin(kShockAngle);
      if constexpr (sim::ndim >= 2) {
        primitive[ArrayIndex(hydro_index::iv2)] =
            -static_cast<Real>(8.25) * std::cos(kShockAngle);
      }
      primitive[ArrayIndex(hydro_index::ien)] = static_cast<Real>(116.5);
      return primitive;
    }

    [[nodiscard]] Real ShockLineX(const Real y, const Real time) {
      return kShockFootX + (y * kInvTanShockAngle) + (kShockSpeedX * time);
    }

    [[nodiscard]] bool IsPostShock(const Real x, const Real y, const Real time) {
      return x < ShockLineX(y, time);
    }

    void FillFaceWithState(MeshBlock* block, const Face face,
                           const HydroState& primitive) {
      const int i_inner_begin = sim::nghost;
      const int i_inner_end = sim::nghost + ::block::nx1;
      const int j_inner_begin = (sim::ndim >= 2) ? sim::nghost : 0;
      const int j_inner_end = (sim::ndim >= 2) ? sim::nghost + ::block::nx2 : 1;
      const int k_inner_begin = (sim::ndim >= 3) ? sim::nghost : 0;
      const int k_inner_end = (sim::ndim >= 3) ? sim::nghost + ::block::nx3 : 1;

      if (face == Face::x1_lower) {
        for (int k = k_inner_begin; k < k_inner_end; ++k) {
          for (int j = 0; j < ::block::total_nx2; ++j) {
            for (int i = 0; i < sim::nghost; ++i) {
              detail::StorePrimitive(block, i, j, k, primitive);
            }
          }
        }
        return;
      }

      if (face == Face::x2_upper) {
        for (int k = k_inner_begin; k < k_inner_end; ++k) {
          for (int j = j_inner_end; j < j_inner_end + sim::nghost; ++j) {
            for (int i = i_inner_begin; i < i_inner_end; ++i) {
              detail::StorePrimitive(block, i, j, k, primitive);
            }
          }
        }
      }
    }

  }  // namespace

  /** @brief Return the identifier for the double Mach reflection problem. */
  const char* Name() { return "double_mach"; }

  /**
   * @brief Initialize the Woodward-Colella oblique shock at `t=0`.
   * @param config Global simulation configuration.
   * @param block Block whose active cells are initialized.
   */
  void InitializeBlock(const SimulationConfig& config, MeshBlock* block) {
    (void)config;
    const HydroState preshock = PreShockPrimitive();
    const HydroState postshock = PostShockPrimitive();
    detail::InitializeCells(block, [&](const int, const int, const int, const Real x,
                                       const Real y, const Real, HydroState* primitive) {
      *primitive = IsPostShock(x, y, static_cast<Real>(0.0)) ? postshock : preshock;
    });
  }

  bool FillBoundary(const SimulationConfig& config, MeshBlock* block, const Face face,
                    const BoundaryType type, const Real time) {
    (void)config;
    const HydroState preshock = PreShockPrimitive();
    const HydroState postshock = PostShockPrimitive();
    const int i_inner_begin = sim::nghost;
    const int i_inner_end = sim::nghost + ::block::nx1;
    const int j_inner_begin = (sim::ndim >= 2) ? sim::nghost : 0;
    const int j_inner_end = (sim::ndim >= 2) ? sim::nghost + ::block::nx2 : 1;
    const int k_inner_begin = (sim::ndim >= 3) ? sim::nghost : 0;
    const int k_inner_end = (sim::ndim >= 3) ? sim::nghost + ::block::nx3 : 1;

    if (face == Face::x1_lower) {
      FillFaceWithState(block, face, postshock);
      return true;
    }

    if (face == Face::x2_upper) {
      for (int k = k_inner_begin; k < k_inner_end; ++k) {
        for (int j = j_inner_end; j < j_inner_end + sim::nghost; ++j) {
          for (int i = i_inner_begin; i < i_inner_end; ++i) {
            const Real x = detail::Coordinate(*block, 0, i);
            const Real y = detail::Coordinate(*block, 1, j);
            detail::StorePrimitive(block, i, j, k,
                                   IsPostShock(x, y, time) ? postshock : preshock);
          }
        }
      }
      return true;
    }

    if (face == Face::x2_lower) {
      for (int k = k_inner_begin; k < k_inner_end; ++k) {
        for (int j = 0; j < sim::nghost; ++j) {
          for (int i = i_inner_begin; i < i_inner_end; ++i) {
            const Real x = detail::Coordinate(*block, 0, i);
            const bool exact_postshock = x < ShockLineX(static_cast<Real>(0.0), time);
            if (exact_postshock) {
              detail::StorePrimitive(block, i, j, k, postshock);
              continue;
            }

            for (int n = 0; n < sim::nvar; ++n) {
              block->conserved(n, k, j, i) = block->conserved(n, k, j_inner_begin + j, i);
              if (type == BoundaryType::reflecting &&
                  n == hydro_index::MomentumIndex(1)) {
                block->conserved(n, k, j, i) =
                    -block->conserved(n, k, j_inner_begin + j, i);
              }
            }
          }
        }
      }
      return true;
    }

    return false;
  }

}  // namespace problem
