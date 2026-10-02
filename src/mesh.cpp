/**
 * @file mesh.cpp
 * @brief Block-structured mesh construction and timestep driver implementation.
 */

#include "mesh.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "boundary.hpp"
#include "decs.hpp"
#include "hydro.hpp"
#include "io.hpp"
#include "parallel.hpp"
#include "problem.hpp"

namespace {

  /**
   * @brief Compute global cell widths from the runtime configuration.
   * @param config Simulation configuration.
   * @return Cell spacing along each coordinate direction.
   */
  std::array<Real, 3> ComputeDx(const SimulationConfig& config) {
    return {
        (config.x1max - config.x1min) / static_cast<Real>(config.nx1),
        (sim::ndim >= 2) ? (config.x2max - config.x2min) / static_cast<Real>(config.nx2)
                         : static_cast<Real>(1.0),
        (sim::ndim >= 3) ? (config.x3max - config.x3min) / static_cast<Real>(config.nx3)
                         : static_cast<Real>(1.0)};
  }

  int RowMajorIndex(const std::array<int, 3>& logical,
                    const std::array<int, 3>& block_counts) {
    return logical[0] + (block_counts[0] * (logical[1] + (block_counts[1] * logical[2])));
  }

  int MaxActiveBlockCount(const std::array<int, 3>& block_counts) {
    int maximum = block_counts[0];
    if constexpr (sim::ndim >= 2) {
      maximum = std::max(maximum, block_counts[1]);
    }
    if constexpr (sim::ndim >= 3) {
      maximum = std::max(maximum, block_counts[2]);
    }
    return maximum;
  }

  int NextPowerOfTwo(const int value) {
    int power = 1;
    while (power < value) {
      power <<= 1;
    }
    return power;
  }

  int BitsForExtent(const int extent) {
    int bits = 0;
    int remaining = extent;
    while (remaining > 1) {
      remaining >>= 1;
      ++bits;
    }
    return bits;
  }

  void CheckCurveBitBudget(const int bits, const BlockIndexScheme scheme) {
    if ((bits * sim::ndim) > 63) {
      throw std::runtime_error(std::string("block index scheme '") +
                               block_index::Name(scheme) +
                               "' exceeds 63 curve bits; reduce block counts");
    }
  }

  std::uint64_t MortonKey(const std::array<int, 3>& logical, const int bits) {
    if constexpr (sim::ndim == 1) {
      return static_cast<std::uint64_t>(logical[0]);
    }
    if (bits == 0) {
      return 0;
    }

    std::uint64_t key = 0;
    for (int bit = 0; bit < bits; ++bit) {
      for (int dim = 0; dim < sim::ndim; ++dim) {
        const auto value =
            static_cast<std::uint64_t>((logical[ArrayIndex(dim)] >> bit) & 1);
        key |= value << ((bit * sim::ndim) + dim);
      }
    }
    return key;
  }

  std::uint64_t HilbertKey(std::array<int, 3> logical, const int bits) {
    if constexpr (sim::ndim == 1) {
      return static_cast<std::uint64_t>(logical[0]);
    }
    if (bits == 0) {
      return 0;
    }

    std::array<std::uint64_t, 3> axes = {static_cast<std::uint64_t>(logical[0]),
                                         static_cast<std::uint64_t>(logical[1]),
                                         static_cast<std::uint64_t>(logical[2])};
    const std::uint64_t highest_bit = std::uint64_t{1} << (bits - 1);

    for (std::uint64_t q = highest_bit; q > 1; q >>= 1) {
      const std::uint64_t p = q - 1;
      for (int dim = 0; dim < sim::ndim; ++dim) {
        if ((axes[ArrayIndex(dim)] & q) != 0U) {
          axes[0] ^= p;
        } else {
          const std::uint64_t flip = (axes[0] ^ axes[ArrayIndex(dim)]) & p;
          axes[0] ^= flip;
          axes[ArrayIndex(dim)] ^= flip;
        }
      }
    }

    for (int dim = 1; dim < sim::ndim; ++dim) {
      axes[ArrayIndex(dim)] ^= axes[ArrayIndex(dim - 1)];
    }

    std::uint64_t transform = 0;
    for (std::uint64_t q = highest_bit; q > 1; q >>= 1) {
      if ((axes[ArrayIndex(sim::ndim - 1)] & q) != 0U) {
        transform ^= q - 1;
      }
    }
    for (int dim = 0; dim < sim::ndim; ++dim) {
      axes[ArrayIndex(dim)] ^= transform;
    }

    std::uint64_t key = 0;
    for (int bit = bits - 1; bit >= 0; --bit) {
      for (int dim = 0; dim < sim::ndim; ++dim) {
        key <<= 1;
        key |= (axes[ArrayIndex(dim)] >> bit) & 1U;
      }
    }
    return key;
  }

}  // namespace

/** @brief Allocate block-local state and work arrays. */
MeshBlock::MeshBlock()
    : conserved({sim::nvar, block::total_nx3, block::total_nx2, block::total_nx1}),
      stage({sim::nvar, block::total_nx3, block::total_nx2, block::total_nx1}),
      scratch({sim::nvar, block::total_nx3, block::total_nx2, block::total_nx1}),
      fluxes{
          StateArray({sim::nvar, block::total_nx3, block::total_nx2, block::total_nx1}),
          StateArray({sim::nvar, block::total_nx3, block::total_nx2, block::total_nx1}),
          StateArray({sim::nvar, block::total_nx3, block::total_nx2, block::total_nx1})} {
}

/**
 * @brief Construct the mesh decomposition and initialize locally owned blocks.
 * @param config Global simulation configuration.
 * @param parallel MPI context used for block ownership and collectives.
 */
Mesh::Mesh(SimulationConfig config, const ParallelContext* parallel)
    : config_(std::move(config)), parallel_(parallel) {
  if (config_.nx1 % block::nx1 != 0) {
    throw std::runtime_error("nx1 must be divisible by BLOCK_NX1");
  }
  if constexpr (sim::ndim >= 2) {
    if (config_.nx2 % block::nx2 != 0) {
      throw std::runtime_error("nx2 must be divisible by BLOCK_NX2");
    }
  }
  if constexpr (sim::ndim >= 3) {
    if (config_.nx3 % block::nx3 != 0) {
      throw std::runtime_error("nx3 must be divisible by BLOCK_NX3");
    }
  }

  block_counts_[0] = config_.nx1 / block::nx1;
  block_counts_[1] = (sim::ndim >= 2) ? config_.nx2 / block::nx2 : 1;
  block_counts_[2] = (sim::ndim >= 3) ? config_.nx3 / block::nx3 : 1;
  total_blocks_ = block_counts_[0] * block_counts_[1] * block_counts_[2];
  InitializeBlockIndexMap();
  InitializeBlocks();
}

/** @brief Run the simulation loop and emit periodic diagnostics and outputs. */
void Mesh::Run() {
  WriteOutput();
  ParallelContext::Barrier();
  double active_elapsed = 0.0;
  bool wrote_output_after_advance = false;
  while (((config_.max_steps < 0) || (step_ < config_.max_steps)) &&
         (time_ < config_.final_time)) {
    const double advance_start = ParallelContext::WallTime();
    Advance();
    active_elapsed += ParallelContext::WallTime() - advance_start;
    wrote_output_after_advance = false;
    if (parallel_->is_root()) {
      std::printf("n: %d, t: %.4g, dt: %.4g\n", step_, time_, dt_);
    }
    if (config_.output_interval > 0 && (step_ % config_.output_interval == 0)) {
      WriteOutput();
      wrote_output_after_advance = true;
    }
    if (time_ >= config_.final_time) {
      break;
    }
    if (dt_ <= static_cast<Real>(0.0)) {
      if (parallel_->is_root()) {
        std::cout << "timestep has become non-positive, stopping simulation\n";
      }
      break;
    }
  }
  if (step_ > 0 && !wrote_output_after_advance) {
    WriteOutput();
  }
  ParallelContext::Barrier();
  if (parallel_->is_root() && active_elapsed > 0.0) {
    const double active_cells = static_cast<double>(config_.nx1) *
                                static_cast<double>(config_.nx2) *
                                static_cast<double>(config_.nx3);
    const double zone_cycles = active_cells * static_cast<double>(step_);
    const double zone_cycles_per_second = zone_cycles / active_elapsed;
    const double zone_cycles_per_second_per_rank =
        zone_cycles_per_second / static_cast<double>(parallel_->size());
    const double rank_minutes =
        active_elapsed * static_cast<double>(parallel_->size()) / 60.0;
    std::cout << "elapsed-s: " << active_elapsed
              << ", zone-cycles/s: " << zone_cycles_per_second
              << ", zone-cycles/s/rank: " << zone_cycles_per_second_per_rank
              << ", active-s: " << active_elapsed
              << ", active-rank-minutes: " << rank_minutes << '\n';
  }
}

/** @brief Advance all local blocks by one predictor-corrector timestep. */
void Mesh::Advance() {
  boundary::ExchangeGhostZones(this);
  const Real dt = std::min(EstimateTimestep() * config_.cfl, config_.final_time - time_);
  dt_ = dt;
  for (MeshBlock& block : local_blocks_) {
    block.scratch = block.conserved;
    AdvanceBlock(&block, block.conserved.ConstView(), dt, block.stage.View());
    block.conserved = block.stage;
  }

  boundary::ExchangeGhostZones(this);
  for (MeshBlock& block : local_blocks_) {
    AdvanceBlock(&block, block.conserved.ConstView(), dt, block.stage.View());
    for (int n = 0; n < sim::nvar; ++n) {
      for (int k = 0; k < ::block::total_nx3; ++k) {
        for (int j = 0; j < ::block::total_nx2; ++j) {
          for (int i = 0; i < ::block::total_nx1; ++i) {
            block.conserved(n, k, j, i) =
                static_cast<Real>(0.5) *
                (block.scratch(n, k, j, i) + block.stage(n, k, j, i));
          }
        }
      }
    }
  }
  time_ += dt;
  ++step_;
}

/** @brief Write the current mesh state and advance the output counter. */
void Mesh::WriteOutput() const {
  io::WriteMesh(*this, config_.output_prefix, output_index_);
  ++output_index_;
}

/** @brief Return a read-only view of one local block's conserved storage. */
ConstStateView Mesh::GetStateView(const std::size_t local_block_index) const {
  return local_blocks_.at(local_block_index).conserved.ConstView();
}

/** @brief Assign blocks to ranks using a static modulo mapping on global block id. */
int Mesh::BlockOwner(const int gid) const { return gid % parallel_->size(); }

/** @brief Return the owner rank of the block at one logical position. */
int Mesh::RankOfBlock(const std::array<int, 3>& logical) const {
  return BlockOwner(GlobalIdOfBlock(logical));
}

/** @brief Return the row-major lookup index for one logical block coordinate. */
int Mesh::LogicalLinearIndex(const std::array<int, 3>& logical) const {
  return RowMajorIndex(logical, block_counts_);
}

/** @brief Flatten logical block coordinates into a unique global block id. */
int Mesh::GlobalIdOfBlock(const std::array<int, 3>& logical) const {
  return logical_to_gid_.at(static_cast<std::size_t>(LogicalLinearIndex(logical)));
}

/** @brief Precompute the configured mapping from logical coordinates to compact gids. */
void Mesh::InitializeBlockIndexMap() {
  logical_to_gid_.assign(static_cast<std::size_t>(total_blocks_), -1);
  if (block_index::scheme == BlockIndexScheme::row_major) {
    for (int bk = 0; bk < block_counts_[2]; ++bk) {
      for (int bj = 0; bj < block_counts_[1]; ++bj) {
        for (int bi = 0; bi < block_counts_[0]; ++bi) {
          const std::array<int, 3> logical{bi, bj, bk};
          logical_to_gid_.at(static_cast<std::size_t>(LogicalLinearIndex(logical))) =
              LogicalLinearIndex(logical);
        }
      }
    }
    return;
  }

  const int padded_extent = NextPowerOfTwo(MaxActiveBlockCount(block_counts_));
  const int bits = BitsForExtent(padded_extent);
  CheckCurveBitBudget(bits, block_index::scheme);

  std::vector<std::pair<std::uint64_t, int>> ordered;
  ordered.reserve(static_cast<std::size_t>(total_blocks_));
  for (int bk = 0; bk < block_counts_[2]; ++bk) {
    for (int bj = 0; bj < block_counts_[1]; ++bj) {
      for (int bi = 0; bi < block_counts_[0]; ++bi) {
        const std::array<int, 3> logical{bi, bj, bk};
        const int logical_linear = LogicalLinearIndex(logical);
        const std::uint64_t key = (block_index::scheme == BlockIndexScheme::morton)
                                      ? MortonKey(logical, bits)
                                      : HilbertKey(logical, bits);
        ordered.emplace_back(key, logical_linear);
      }
    }
  }
  std::ranges::sort(ordered, [](const auto& lhs, const auto& rhs) {
    if (lhs.first != rhs.first) {
      return lhs.first < rhs.first;
    }
    return lhs.second < rhs.second;
  });
  for (std::size_t gid = 0; gid < ordered.size(); ++gid) {
    logical_to_gid_.at(static_cast<std::size_t>(ordered[gid].second)) =
        static_cast<int>(gid);
  }
}

/**
 * @brief Look up the local block index for one global block id.
 * @param gid Global block identifier.
 * @param local_index Output local index on success.
 * @return `true` when the block is owned by this rank.
 */
bool Mesh::LookupLocalBlock(const int gid, std::size_t* local_index) const {
  const auto it = gid_to_local_.find(gid);
  if (it == gid_to_local_.end()) {
    return false;
  }
  *local_index = it->second;
  return true;
}

/** @brief Create and initialize all mesh blocks owned by the calling rank. */
void Mesh::InitializeBlocks() {
  const std::array<Real, 3> dx = ComputeDx(config_);
  for (int bk = 0; bk < block_counts_[2]; ++bk) {
    for (int bj = 0; bj < block_counts_[1]; ++bj) {
      for (int bi = 0; bi < block_counts_[0]; ++bi) {
        const std::array<int, 3> logical{bi, bj, bk};
        const int gid = GlobalIdOfBlock(logical);
        if (BlockOwner(gid) != parallel_->rank()) {
          continue;
        }

        MeshBlock block;
        block.gid = gid;
        block.logical = logical;
        block.cell_offsets = {bi * ::block::nx1, bj * ::block::nx2, bk * ::block::nx3};
        block.dx = dx;
        block.lower = {
            config_.x1min + (dx[0] * static_cast<Real>(block.cell_offsets[0])),
            config_.x2min + (dx[1] * static_cast<Real>(block.cell_offsets[1])),
            config_.x3min + (dx[2] * static_cast<Real>(block.cell_offsets[2]))};
        block.upper = {block.lower[0] + (dx[0] * static_cast<Real>(block::nx1)),
                       block.lower[1] + (dx[1] * static_cast<Real>(block::nx2)),
                       block.lower[2] + (dx[2] * static_cast<Real>(block::nx3))};
        problem::InitializeBlock(config_, &block);
        gid_to_local_[gid] = local_blocks_.size();
        local_blocks_.push_back(std::move(block));
      }
    }
  }
}

/**
 * @brief Advance one block by one flux-divergence update stage.
 * @param block Block providing reusable face-flux storage.
 * @param input Conserved state used to compute directional fluxes.
 * @param dt Timestep size.
 * @param output Output conserved state after the update.
 */
void Mesh::AdvanceBlock(MeshBlock* block, const ConstStateView& input, const Real dt,
                        StateView output) {
  hydro::ComputeFluxX1(input, block->fluxes[0].View());
  if constexpr (sim::ndim >= 2) {
    hydro::ComputeFluxX2(input, block->fluxes[1].View());
  } else {
    block->fluxes[1].Fill(static_cast<Real>(0.0));
  }
  if constexpr (sim::ndim >= 3) {
    hydro::ComputeFluxX3(input, block->fluxes[2].View());
  } else {
    block->fluxes[2].Fill(static_cast<Real>(0.0));
  }
  const std::array<ConstStateView, 3> flux_views = {block->fluxes[0].ConstView(),
                                                    block->fluxes[1].ConstView(),
                                                    block->fluxes[2].ConstView()};
  hydro::UpdateConserved(input, flux_views, block->dx, dt, output);
}

/** @brief Estimate the globally stable timestep from all locally owned blocks. */
Real Mesh::EstimateTimestep() const {
  Real local_dt = static_cast<Real>(1.0e30);
  for (const MeshBlock& block : local_blocks_) {
    local_dt =
        std::min(local_dt, hydro::EstimateDt(block.conserved.ConstView(), block.dx));
  }
  return ParallelContext::Min(local_dt);
}
