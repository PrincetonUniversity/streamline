#ifndef HYDRO_HPP
#define HYDRO_HPP

#include <array>

#include "decs.hpp"
#include "stream_array.hpp"

using HydroState = std::array<Real, sim::nvar>;
using StateArray = StreamArray<Real, 4>;
using StateView = ArrayView<Real, 4>;
using ConstStateView = ArrayView<const Real, 4>;

namespace hydro {

HydroState PrimitiveToConserved(const HydroState& primitive);
HydroState ConservedToPrimitive(const HydroState& conserved);
Real PressureFromConserved(const HydroState& conserved);
const char* FluxName();

void ReconstructFaces(const ConstStateView& primitive, int dir, int k, int j, int i_face,
                      HydroState* left, HydroState* right);
void ComputeFluxX1(const ConstStateView& conserved, StateView flux);
void ComputeFluxX2(const ConstStateView& conserved, StateView flux);
void ComputeFluxX3(const ConstStateView& conserved, StateView flux);
void UpdateConserved(const ConstStateView& conserved, const std::array<ConstStateView, 3>& fluxes,
                     const std::array<Real, 3>& dx, Real dt, StateView updated);
Real EstimateDt(const ConstStateView& conserved, const std::array<Real, 3>& dx);

}  // namespace hydro

#endif  // HYDRO_HPP
