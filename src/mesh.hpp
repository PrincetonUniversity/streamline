/**
 * @file mesh.hpp
 * @brief Block-structured mesh state and timestep driver.
 */

#ifndef MESH_HPP
#define MESH_HPP

#include <array>
#include <cstddef>
#include <unordered_map>
#include <vector>

#include "boundary.hpp"
#include "decs.hpp"
#include "hydro.hpp"
#include "parallel.hpp"

/**
 * @brief One logically rectangular mesh block including ghost-zone storage.
 */
struct MeshBlock {
  /** @brief Global block identifier used for ownership and I/O ordering. */
  int gid = -1;
  /** @brief Block indices in the global logical block lattice. */
  std::array<int, 3> logical{0, 0, 0};
  /** @brief Cell offsets of the active-zone origin in global cell coordinates. */
  std::array<int, 3> cell_offsets{0, 0, 0};
  /** @brief Physical lower corner of the active block region. */
  std::array<Real, 3> lower{0.0, 0.0, 0.0};
  /** @brief Physical upper corner of the active block region. */
  std::array<Real, 3> upper{1.0, 1.0, 1.0};
  /** @brief Cell widths for each coordinate direction. */
  std::array<Real, 3> dx{1.0, 1.0, 1.0};
  /** @brief Conserved variables for active and ghost cells. */
  StateArray conserved;
  /** @brief Temporary storage for the predictor/corrector update stage. */
  StateArray stage;
  /** @brief Snapshot of the previous conserved state during time integration. */
  StateArray scratch;
  /** @brief Directional face flux work arrays ordered as `x1`, `x2`, `x3`. */
  std::array<StateArray, 3> fluxes;

  /** @brief Allocate block-local arrays using compile-time block extents. */
  MeshBlock();
};

/**
 * @brief Owns the block decomposition, local block states, and simulation timestep loop.
 */
class Mesh {
 public:
  /**
   * @brief Construct a mesh decomposition for the provided global configuration.
   * @param config Global mesh dimensions, domain bounds, and runtime options.
   * @param parallel MPI context used for ownership and collectives.
   */
  Mesh(SimulationConfig config, const ParallelContext* parallel);

  /** @brief Run the full simulation until a stop condition is reached. */
  void Run();

  /** @brief Advance the mesh by one timestep using the two-stage update scheme. */
  void Advance();

  /** @brief Write the current mesh state to persistent output. */
  void WriteOutput() const;

  /**
   * @brief Return a read-only view of one local block's conserved state.
   * @param local_block_index Index into `local_blocks()`.
   * @return Const view covering active and ghost cells for that block.
   */
  [[nodiscard]] ConstStateView GetStateView(std::size_t local_block_index) const;

  /** @brief Return the immutable simulation configuration. */
  [[nodiscard]] const SimulationConfig& config() const { return config_; }
  /** @brief Return the MPI context associated with this mesh. */
  [[nodiscard]] const ParallelContext& parallel() const { return *parallel_; }
  /** @brief Return the local blocks owned by the calling rank. */
  [[nodiscard]] const std::vector<MeshBlock>& local_blocks() const {
    return local_blocks_;
  }
  /** @brief Return mutable local blocks owned by the calling rank. */
  [[nodiscard]] std::vector<MeshBlock>& local_blocks() { return local_blocks_; }
  /** @brief Return the number of outputs written so far. */
  [[nodiscard]] int output_index() const { return output_index_; }
  /** @brief Return the current timestep count. */
  [[nodiscard]] int step() const { return step_; }
  /** @brief Return the current simulation time. */
  [[nodiscard]] Real time() const { return time_; }

  /** @brief Return the global number of mesh blocks. */
  [[nodiscard]] int total_blocks() const { return total_blocks_; }

  /**
   * @brief Return the MPI rank responsible for a global block identifier.
   * @param gid Global block identifier.
   * @return Owning rank under the static modulo assignment.
   */
  [[nodiscard]] int BlockOwner(int gid) const;

  /** @brief Return the number of blocks in each logical direction. */
  [[nodiscard]] const std::array<int, 3>& block_counts() const { return block_counts_; }

  /**
   * @brief Return the owner rank of a block at logical coordinates.
   * @param logical Logical block coordinates.
   * @return Rank that owns the block.
   */
  [[nodiscard]] int RankOfBlock(const std::array<int, 3>& logical) const;

  /**
   * @brief Convert logical block coordinates to a global block identifier.
   * @param logical Logical block coordinates.
   * @return Flattened global block identifier.
   */
  [[nodiscard]] int GlobalIdOfBlock(const std::array<int, 3>& logical) const;

  /**
   * @brief Look up the local index of a globally identified block on this rank.
   * @param gid Global block identifier.
   * @param local_index Output local index when the block is present.
   * @return `true` when the block is owned locally.
   */
  bool LookupLocalBlock(int gid, std::size_t* local_index) const;

 private:
  /** @brief Allocate and initialize all blocks owned by the calling rank. */
  void InitializeBlocks();

  /**
   * @brief Advance one block by a single flux-divergence update.
   * @param block Block that provides reusable flux work arrays.
   * @param input Conserved state used to compute face fluxes.
   * @param dt Timestep size.
   * @param output Updated conserved state storage.
   */
  static void AdvanceBlock(MeshBlock* block, const ConstStateView& input, Real dt,
                           StateView output);

  /**
   * @brief Estimate the globally stable timestep over all local blocks.
   * @return Global minimum timestep after an MPI reduction.
   */
  [[nodiscard]] Real EstimateTimestep() const;

  /** @brief Immutable runtime configuration copied from program startup. */
  SimulationConfig config_;
  /** @brief Non-owning MPI context used for collectives and rank queries. */
  const ParallelContext* parallel_ = nullptr;
  /** @brief Mesh blocks assigned to the calling rank. */
  std::vector<MeshBlock> local_blocks_;
  /** @brief Map from global block id to local block vector index. */
  std::unordered_map<int, std::size_t> gid_to_local_;
  /** @brief Number of blocks along each logical direction. */
  std::array<int, 3> block_counts_{1, 1, 1};
  /** @brief Total number of logical blocks in the mesh. */
  int total_blocks_ = 1;
  /** @brief Current timestep counter. */
  int step_ = 0;
  /** @brief Next output sequence number. */
  mutable int output_index_ = 0;
  /** @brief Current simulation time. */
  Real time_ = static_cast<Real>(0.0);
  /** @brief Most recently accepted timestep. */
  Real dt_ = static_cast<Real>(0.0);
};

#endif  // MESH_HPP
