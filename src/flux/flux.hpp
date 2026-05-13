/**
 * @file flux.hpp
 * @brief Internal flux-solver helpers shared across selected solver implementations.
 */

#ifndef FLUX_FLUX_HPP
#define FLUX_FLUX_HPP

#include "hydro.hpp"

namespace hydro::flux {

  /**
   * @brief Compute the physical Euler flux from primitive and conserved variables.
   * @param primitive Primitive state.
   * @param conserved Conserved state corresponding to `primitive`.
   * @param dir Coordinate direction normal to the face.
   * @return Flux vector in the selected direction.
   */
  [[nodiscard]] HydroState FluxFromPrimitive(const HydroState& primitive,
                                             const HydroState& conserved, int dir);

}  // namespace hydro::flux

#endif  // FLUX_FLUX_HPP
