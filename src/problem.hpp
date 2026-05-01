#ifndef PROBLEM_HPP
#define PROBLEM_HPP

#include <utility>

#include "decs.hpp"
#include "hydro.hpp"
#include "mesh.hpp"

namespace problem {

const char* Name();

void InitializeBlock(const SimulationConfig& config, MeshBlock* block);

namespace detail {

inline Real Coordinate(const MeshBlock& block, const int dir, const int index) {
  const int active_index = index - sim::nghost;
  return block.lower[ArrayIndex(dir)] +
         (static_cast<Real>(active_index) + static_cast<Real>(0.5)) *
             block.dx[ArrayIndex(dir)];
}

inline HydroState DefaultPrimitive() {
  HydroState primitive{};
  primitive[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
  primitive[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1.0);
  primitive[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(0.0);
  if constexpr (sim::ndim >= 2) {
    primitive[ArrayIndex(hydro_index::iv2)] = static_cast<Real>(0.0);
  }
  if constexpr (sim::ndim >= 3) {
    primitive[ArrayIndex(hydro_index::iv3)] = static_cast<Real>(0.0);
  }
  return primitive;
}

template <typename Initializer>
void InitializeCells(MeshBlock* block, Initializer&& initializer) {
  block->conserved.Fill(static_cast<Real>(0.0));
  const int k_begin = (sim::ndim >= 3) ? sim::nghost : 0;
  const int k_end = (sim::ndim >= 3) ? sim::nghost + ::block::nx3 : 1;
  const int j_begin = (sim::ndim >= 2) ? sim::nghost : 0;
  const int j_end = (sim::ndim >= 2) ? sim::nghost + ::block::nx2 : 1;
  const int i_begin = sim::nghost;
  const int i_end = sim::nghost + ::block::nx1;

  for (int k = k_begin; k < k_end; ++k) {
    for (int j = j_begin; j < j_end; ++j) {
      for (int i = i_begin; i < i_end; ++i) {
        HydroState primitive = DefaultPrimitive();
        const Real x = Coordinate(*block, 0, i);
        const Real y = (sim::ndim >= 2) ? Coordinate(*block, 1, j) : static_cast<Real>(0.0);
        const Real z = (sim::ndim >= 3) ? Coordinate(*block, 2, k) : static_cast<Real>(0.0);

        std::forward<Initializer>(initializer)(i, j, k, x, y, z, &primitive);

        const HydroState conserved = hydro::PrimitiveToConserved(primitive);
        for (int n = 0; n < sim::nvar; ++n) {
          block->conserved(n, k, j, i) = conserved[ArrayIndex(n)];
        }
      }
    }
  }
}

}  // namespace detail

}  // namespace problem

#endif  // PROBLEM_HPP
