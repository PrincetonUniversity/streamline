/**
 * @file problem.hpp
 * @brief Problem-generator interface shared by all initial-condition implementations.
 */

#ifndef PROBLEM_HPP
#define PROBLEM_HPP

#include "boundary.hpp"
#include "decs.hpp"
#include "hydro.hpp"
#include "mesh.hpp"

/**
 * @brief Problem-generator interface selected by the linked problem source in
 * `src/pgen/`.
 */
namespace problem {

  /**
   * @brief Return the problem name used in diagnostics and output metadata.
   * @return Short identifier for the active problem generator.
   */
  [[nodiscard]] const char* Name();

  void InitializeBlock(const SimulationConfig& config, MeshBlock* block);

  /**
   * @brief Optionally fill a physical boundary with problem-specific ghost values.
   * @param config Global simulation configuration.
   * @param block Block whose ghost cells may be modified.
   * @param face Exterior face being filled.
   * @param type Configured boundary condition for the face.
   * @param time Current simulation time.
   * @return `true` when the problem generator handled the boundary.
   */
  [[nodiscard]] bool FillBoundary(const SimulationConfig& config, MeshBlock* block,
                                  Face face, BoundaryType type, Real time);

  /**
   * @brief Inline helpers shared by concrete problem generators.
   */
  namespace detail {

    /**
     * @brief Compute a cell-center coordinate for one logical index.
     * @param block Block providing lower bounds and cell spacing.
     * @param dir Coordinate direction.
     * @param index Zone index including ghost-zone offsets.
     * @return Physical coordinate at the cell center.
     */
    [[nodiscard]] inline Real Coordinate(const MeshBlock& block, const int dir,
                                         const int index) {
      const int active_index = index - sim::nghost;
      return block.lower[ArrayIndex(dir)] +
             ((static_cast<Real>(active_index) + static_cast<Real>(0.5)) *
              block.dx[ArrayIndex(dir)]);
    }

    /**
     * @brief Build a quiescent unit primitive state compatible with the active
     * dimensionality.
     * @return Primitive state with density and pressure equal to one.
     */
    [[nodiscard]] inline HydroState DefaultPrimitive() {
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

    /**
     * @brief Convert a primitive state and store it into one block cell.
     * @param block Block whose conserved array is updated.
     * @param i Cell index along `x1`, including ghost zones.
     * @param j Cell index along `x2`, including ghost zones.
     * @param k Cell index along `x3`, including ghost zones.
     * @param primitive Primitive state to store.
     */
    inline void StorePrimitive(MeshBlock* block, const int i, const int j, const int k,
                               const HydroState& primitive) {
      const HydroState conserved = hydro::PrimitiveToConserved(primitive);
      for (int n = 0; n < sim::nvar; ++n) {
        block->conserved(n, k, j, i) = conserved[ArrayIndex(n)];
      }
    }

    /**
     * @brief Initialize all active cells in a block from a primitive-state callback.
     * @tparam Initializer Callable receiving `(i, j, k, x, y, z, primitive*)`.
     * @param block Block whose active zones are initialized.
     * @param initializer Callback that mutates the primitive state for one cell.
     */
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
            const Real y =
                (sim::ndim >= 2) ? Coordinate(*block, 1, j) : static_cast<Real>(0.0);
            const Real z =
                (sim::ndim >= 3) ? Coordinate(*block, 2, k) : static_cast<Real>(0.0);

            initializer(i, j, k, x, y, z, &primitive);

            StorePrimitive(block, i, j, k, primitive);
          }
        }
      }
    }

  }  // namespace detail

}  // namespace problem

#endif  // PROBLEM_HPP
