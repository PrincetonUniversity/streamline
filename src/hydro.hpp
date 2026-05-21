/**
 * @file hydro.hpp
 * @brief Hydrodynamic state definitions and finite-volume update interfaces.
 */

#ifndef HYDRO_HPP
#define HYDRO_HPP

#include <array>

#include "decs.hpp"
#include "stream_array.hpp"

/** @brief Primitive or conserved hydrodynamic state stored in variable-index order. */
using HydroState = std::array<Real, sim::nvar>;

/** @brief Four-dimensional storage for state components over block-local zones. */
using StateArray = StreamArray<Real, 4>;

/** @brief Mutable view into block-local state storage ordered as `(n, k, j, i)`. */
using StateView = ArrayView<Real, 4>;

/** @brief Read-only view into block-local state storage ordered as `(n, k, j, i)`. */
using ConstStateView = ArrayView<const Real, 4>;

/**
 * @brief Hydrodynamic reconstruction, Riemann solve, and update routines.
 */
namespace hydro {

  /**
   * @brief Convert primitive variables to conserved variables.
   * @param primitive Primitive state ordered by `hydro_index`.
   * @return Conserved state with density and pressure clipped to the configured floors.
   */
  [[nodiscard]] HydroState PrimitiveToConserved(const HydroState& primitive);

  /**
   * @brief Convert conserved variables to primitive variables.
   * @param conserved Conserved state ordered by `hydro_index`.
   * @return Primitive state with density and pressure clipped to the configured floors.
   */
  [[nodiscard]] HydroState ConservedToPrimitive(const HydroState& conserved);

  /**
   * @brief Recover thermodynamic pressure from a conserved state.
   * @param conserved Conserved state ordered by `hydro_index`.
   * @return Pressure component of the corresponding primitive state.
   */
  [[nodiscard]] Real PressureFromConserved(const HydroState& conserved);

  /**
   * @brief Report the build-selected flux solver name.
   * @return Solver name used in output metadata.
   */
  [[nodiscard]] const char* FluxName();

  /**
   * @brief Evaluate the build-selected interface flux for one face.
   * @param left Primitive state on the lower side of the face.
   * @param right Primitive state on the upper side of the face.
   * @param dir Coordinate direction normal to the face.
   * @return Conserved-variable flux for the selected solver.
   */
  [[nodiscard]] HydroState InterfaceFlux(const HydroState& left, const HydroState& right,
                                         int dir);

  void ReconstructFaces(const ConstStateView& primitive, int dir, int k, int j,
                        int i_face, HydroState* left, HydroState* right);

  void ComputeFluxX1(const ConstStateView& conserved, StateView flux);

  void ComputeFluxX2(const ConstStateView& conserved, StateView flux);

  void ComputeFluxX3(const ConstStateView& conserved, StateView flux);

  void UpdateConserved(const ConstStateView& conserved,
                       const std::array<ConstStateView, 3>& fluxes,
                       const std::array<Real, 3>& dx, Real dt, StateView updated);

  [[nodiscard]] Real EstimateDt(const ConstStateView& conserved,
                                const std::array<Real, 3>& dx);

}  // namespace hydro

#endif  // HYDRO_HPP
