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

  /**
   * @brief Reconstruct left and right primitive states at one face.
   * @param primitive Primitive-state view that includes ghost zones.
   * @param dir Coordinate direction normal to the face.
   * @param k Face index along `x3` or owning cell index in lower-dimensional runs.
   * @param j Face index along `x2` or owning cell index in one-dimensional runs.
   * @param i_face Face index along the normal direction.
   * @param left Output primitive state on the lower side of the face.
   * @param right Output primitive state on the upper side of the face.
   */
  void ReconstructFaces(const ConstStateView& primitive, int dir, int k, int j,
                        int i_face, HydroState* left, HydroState* right);

  /**
   * @brief Compute conserved-variable fluxes on `x1` faces.
   * @param conserved Conserved state view that includes ghost zones.
   * @param flux Output face-centered flux storage.
   */
  void ComputeFluxX1(const ConstStateView& conserved, StateView flux);

  /**
   * @brief Compute conserved-variable fluxes on `x2` faces.
   * @param conserved Conserved state view that includes ghost zones.
   * @param flux Output face-centered flux storage.
   */
  void ComputeFluxX2(const ConstStateView& conserved, StateView flux);

  /**
   * @brief Compute conserved-variable fluxes on `x3` faces.
   * @param conserved Conserved state view that includes ghost zones.
   * @param flux Output face-centered flux storage.
   */
  void ComputeFluxX3(const ConstStateView& conserved, StateView flux);

  /**
   * @brief Apply the flux divergence to produce an updated conserved state.
   * @param conserved Input conserved state view.
   * @param fluxes Directional flux views ordered as `x1`, `x2`, `x3`.
   * @param dx Cell widths for each coordinate direction.
   * @param dt Timestep size.
   * @param updated Output storage for the updated active zones.
   */
  void UpdateConserved(const ConstStateView& conserved,
                       const std::array<ConstStateView, 3>& fluxes,
                       const std::array<Real, 3>& dx, Real dt, StateView updated);

  /**
   * @brief Estimate a stable timestep from the local CFL wave-speed limit.
   * @param conserved Conserved state view that includes ghost zones.
   * @param dx Cell widths for each coordinate direction.
   * @return Minimum stable timestep over active cells in the block.
   */
  [[nodiscard]] Real EstimateDt(const ConstStateView& conserved,
                                const std::array<Real, 3>& dx);

}  // namespace hydro

#endif  // HYDRO_HPP
