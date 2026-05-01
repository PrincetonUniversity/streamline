#ifndef MESH_HPP
#define MESH_HPP

#include <array>
#include <unordered_map>
#include <vector>

#include "boundary.hpp"
#include "decs.hpp"
#include "hydro.hpp"
#include "parallel.hpp"

struct MeshBlock {
  int gid = -1;
  std::array<int, 3> logical{0, 0, 0};
  std::array<int, 3> cell_offsets{0, 0, 0};
  std::array<Real, 3> lower{0.0, 0.0, 0.0};
  std::array<Real, 3> upper{1.0, 1.0, 1.0};
  std::array<Real, 3> dx{1.0, 1.0, 1.0};
  StateArray conserved;
  StateArray stage;
  StateArray scratch;
  std::array<StateArray, 3> fluxes;

  MeshBlock();
};

class Mesh {
 public:
  Mesh(const SimulationConfig& config, const ParallelContext* parallel);

  void Run();
  void Advance();
  void WriteOutput() const;
  ConstStateView GetStateView(std::size_t local_block_index) const;

  const SimulationConfig& config() const { return config_; }
  const ParallelContext& parallel() const { return *parallel_; }
  const std::vector<MeshBlock>& local_blocks() const { return local_blocks_; }
  std::vector<MeshBlock>& local_blocks() { return local_blocks_; }
  int output_index() const { return output_index_; }
  int step() const { return step_; }
  Real time() const { return time_; }

  int total_blocks() const { return total_blocks_; }
  int BlockOwner(int gid) const;
  const std::array<int, 3>& block_counts() const { return block_counts_; }
  int RankOfBlock(const std::array<int, 3>& logical) const;
  int GlobalIdOfBlock(const std::array<int, 3>& logical) const;
 bool LookupLocalBlock(int gid, std::size_t* local_index) const;

 private:
  void InitializeBlocks();
  void AdvanceBlock(MeshBlock* block, const ConstStateView& input, Real dt, StateView output);
  Real EstimateTimestep() const;

  SimulationConfig config_;
  const ParallelContext* parallel_ = nullptr;
  std::vector<MeshBlock> local_blocks_;
  std::unordered_map<int, std::size_t> gid_to_local_;
  std::array<int, 3> block_counts_{1, 1, 1};
  int total_blocks_ = 1;
  int step_ = 0;
  int output_index_ = 0;
  Real time_ = static_cast<Real>(0.0);
  Real dt_ = static_cast<Real>(0.0);
};

#endif  // MESH_HPP
