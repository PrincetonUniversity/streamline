/**
 * @file self_tests.cpp
 * @brief Lightweight correctness checks for the solver.
 */

#include "self_tests.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <vector>

#include "boundary.hpp"
#include "decs.hpp"
#include "hydro.hpp"
#include "mesh.hpp"
#include "parallel.hpp"

namespace {

  bool NearlyEqual(const Real a, const Real b,
                   const Real tol = static_cast<Real>(1.0e-10)) {
    return std::abs(a - b) <= tol;
  }

  SimulationConfig BlockIndexTestConfig() {
    SimulationConfig config;
    if constexpr (sim::ndim == 1) {
      config.nx1 = 4 * block::nx1;
      config.nx2 = 1;
      config.nx3 = 1;
    } else if constexpr (sim::ndim == 2) {
      config.nx1 = 3 * block::nx1;
      config.nx2 = 2 * block::nx2;
      config.nx3 = 1;
    } else {
      config.nx1 = 3 * block::nx1;
      config.nx2 = 2 * block::nx2;
      config.nx3 = 2 * block::nx3;
    }
    config.max_steps = 0;
    config.output_interval = 0;
    return config;
  }

  std::vector<std::array<int, 3>> ExpectedBlockOrder() {
    if constexpr (sim::ndim == 1) {
      return {{{0, 0, 0}}, {{1, 0, 0}}, {{2, 0, 0}}, {{3, 0, 0}}};
    }

    switch (block_index::scheme) {
      case BlockIndexScheme::row_major:
        if constexpr (sim::ndim == 2) {
          return {{{0, 0, 0}}, {{1, 0, 0}}, {{2, 0, 0}},
                  {{0, 1, 0}}, {{1, 1, 0}}, {{2, 1, 0}}};
        }
        return {{{0, 0, 0}}, {{1, 0, 0}}, {{2, 0, 0}}, {{0, 1, 0}},
                {{1, 1, 0}}, {{2, 1, 0}}, {{0, 0, 1}}, {{1, 0, 1}},
                {{2, 0, 1}}, {{0, 1, 1}}, {{1, 1, 1}}, {{2, 1, 1}}};
      case BlockIndexScheme::morton:
        if constexpr (sim::ndim == 2) {
          return {{{0, 0, 0}}, {{1, 0, 0}}, {{0, 1, 0}},
                  {{1, 1, 0}}, {{2, 0, 0}}, {{2, 1, 0}}};
        }
        return {{{0, 0, 0}}, {{1, 0, 0}}, {{0, 1, 0}}, {{1, 1, 0}},
                {{0, 0, 1}}, {{1, 0, 1}}, {{0, 1, 1}}, {{1, 1, 1}},
                {{2, 0, 0}}, {{2, 1, 0}}, {{2, 0, 1}}, {{2, 1, 1}}};
      case BlockIndexScheme::hilbert:
        if constexpr (sim::ndim == 2) {
          return {{{0, 0, 0}}, {{1, 0, 0}}, {{1, 1, 0}},
                  {{0, 1, 0}}, {{2, 1, 0}}, {{2, 0, 0}}};
        }
        return {{{0, 0, 0}}, {{0, 1, 0}}, {{1, 1, 0}}, {{1, 0, 0}},
                {{1, 0, 1}}, {{1, 1, 1}}, {{0, 1, 1}}, {{0, 0, 1}},
                {{2, 1, 1}}, {{2, 0, 1}}, {{2, 0, 0}}, {{2, 1, 0}}};
    }
    return {};
  }

  bool CheckPhysicalBoundaries(const ParallelContext& parallel) {
    SimulationConfig config;
    config.nx1 = block::nx1;
    config.nx2 = (sim::ndim >= 2) ? block::nx2 : 1;
    config.nx3 = (sim::ndim >= 3) ? block::nx3 : 1;
    config.max_steps = 0;
    config.output_interval = 0;
    Mesh mesh(config, &parallel);
    if (mesh.local_blocks().empty()) {
      return true;
    }

    MeshBlock& block = mesh.local_blocks().front();
    const auto cell_value = [](const int n, const int k, const int j, const int i) {
      return static_cast<Real>(((n + 1) * 100000) + (k * 1000) + (j * 100) + i);
    };
    const auto seed = [&]() {
      for (int n = 0; n < sim::nvar; ++n) {
        for (int k = 0; k < block::total_nx3; ++k) {
          for (int j = 0; j < block::total_nx2; ++j) {
            for (int i = 0; i < block::total_nx1; ++i) {
              block.conserved(n, k, j, i) = cell_value(n, k, j, i);
            }
          }
        }
      }
    };
    const auto check_face = [&](const Face face, const BoundaryType type) {
      seed();
      boundary::FillPhysicalBoundary(&block, face, type);
      const int dim = FaceDimension(face);
      const bool upper = FaceIsUpper(face);
      const int begin = sim::nghost;
      int extent = block::nx1;
      if (dim == 1) {
        extent = block::nx2;
      } else if (dim == 2) {
        extent = block::nx3;
      }
      const auto expected_value = [&](const int n, const int k, const int j, const int i,
                                      const int offset) {
        Real expected = cell_value(n, k, j, i);
        if (type == BoundaryType::reflecting && n == hydro_index::MomentumIndex(dim)) {
          expected = -expected;
        }
        return expected;
      };
      for (int n = 0; n < sim::nvar; ++n) {
        for (int offset = 0; offset < sim::nghost; ++offset) {
          int source_offset = 0;
          if (type == BoundaryType::outflow) {
            source_offset = upper ? extent - 1 : 0;
          } else if (upper) {
            source_offset = extent - 1 - offset;
          } else {
            source_offset = sim::nghost - 1 - offset;
          }
          const int source = begin + source_offset;
          const int destination = upper ? begin + extent + offset : offset;
          if (dim == 0) {
            for (int k = 0; k < block::total_nx3; ++k) {
              for (int j = 0; j < block::total_nx2; ++j) {
                const Real expected = expected_value(n, k, j, source, offset);
                if (!NearlyEqual(block.conserved(n, k, j, destination), expected)) {
                  std::cerr << "boundary self-test mismatch face="
                            << static_cast<int>(face)
                            << " type=" << static_cast<int>(type) << " n=" << n
                            << " offset=" << offset << " k=" << k << " j=" << j
                            << " i=" << destination << '\n';
                  return false;
                }
              }
            }
          } else if (dim == 1) {
            for (int k = 0; k < block::total_nx3; ++k) {
              for (int i = sim::nghost; i < sim::nghost + block::nx1; ++i) {
                const Real expected = expected_value(n, k, source, i, offset);
                if (!NearlyEqual(block.conserved(n, k, destination, i), expected)) {
                  std::cerr << "boundary self-test mismatch face="
                            << static_cast<int>(face)
                            << " type=" << static_cast<int>(type) << " n=" << n
                            << " offset=" << offset << " k=" << k << " j=" << destination
                            << " i=" << i << '\n';
                  return false;
                }
              }
            }
          } else if constexpr (sim::ndim >= 3) {
            for (int j = sim::nghost; j < sim::nghost + block::nx2; ++j) {
              for (int i = sim::nghost; i < sim::nghost + block::nx1; ++i) {
                const Real expected = expected_value(n, source, j, i, offset);
                if (!NearlyEqual(block.conserved(n, destination, j, i), expected)) {
                  std::cerr << "boundary self-test mismatch face="
                            << static_cast<int>(face)
                            << " type=" << static_cast<int>(type) << " n=" << n
                            << " offset=" << offset << " k=" << destination << " j=" << j
                            << " i=" << i << '\n';
                  return false;
                }
              }
            }
          }
        }
      }
      return true;
    };
    for (int face_value = 0; face_value < 2 * sim::ndim; ++face_value) {
      const Face face = static_cast<Face>(face_value);
      if (!check_face(face, BoundaryType::outflow) ||
          !check_face(face, BoundaryType::reflecting)) {
        return false;
      }
    }
    return true;
  }

  bool CheckBlockIndexing(const ParallelContext& parallel) {
    SimulationConfig config = BlockIndexTestConfig();
    Mesh mesh(config, &parallel);
    const int total_blocks = mesh.total_blocks();
    std::vector<int> gid_to_linear(static_cast<std::size_t>(total_blocks), -1);

    for (int bk = 0; bk < mesh.block_counts()[2]; ++bk) {
      for (int bj = 0; bj < mesh.block_counts()[1]; ++bj) {
        for (int bi = 0; bi < mesh.block_counts()[0]; ++bi) {
          const std::array<int, 3> logical{bi, bj, bk};
          const int gid = mesh.GlobalIdOfBlock(logical);
          if (gid < 0 || gid >= total_blocks) {
            return false;
          }
          const auto gid_index = static_cast<std::size_t>(gid);
          if (gid_to_linear[gid_index] != -1) {
            return false;
          }
          gid_to_linear[gid_index] =
              bi + (mesh.block_counts()[0] * (bj + (mesh.block_counts()[1] * bk)));
          if (mesh.RankOfBlock(logical) != mesh.BlockOwner(gid)) {
            return false;
          }
        }
      }
    }

    for (const int entry : gid_to_linear) {
      if (entry < 0) {
        return false;
      }
    }

    const std::vector<std::array<int, 3>> expected = ExpectedBlockOrder();
    for (std::size_t gid = 0; gid < expected.size(); ++gid) {
      const std::array<int, 3>& logical = expected[gid];
      if (mesh.GlobalIdOfBlock(logical) != static_cast<int>(gid)) {
        return false;
      }
    }
    return true;
  }

  bool CheckMeshValidation(const ParallelContext& parallel) {
    bool passed = true;

    SimulationConfig invalid_x1;
    invalid_x1.nx1 = block::nx1 + 1;
    invalid_x1.nx2 = (sim::ndim >= 2) ? block::nx2 : 1;
    invalid_x1.nx3 = (sim::ndim >= 3) ? block::nx3 : 1;
    bool caught_invalid_x1 = false;
    try {
      Mesh mesh(invalid_x1, &parallel);
      (void)mesh;
    } catch (const std::runtime_error&) {
      caught_invalid_x1 = true;
    }
    passed = passed && caught_invalid_x1;

    if constexpr (sim::ndim >= 2) {
      SimulationConfig invalid_x2;
      invalid_x2.nx1 = block::nx1;
      invalid_x2.nx2 = block::nx2 + 1;
      invalid_x2.nx3 = (sim::ndim >= 3) ? block::nx3 : 1;
      bool caught_invalid_x2 = false;
      try {
        Mesh mesh(invalid_x2, &parallel);
        (void)mesh;
      } catch (const std::runtime_error&) {
        caught_invalid_x2 = true;
      }
      passed = passed && caught_invalid_x2;
    }

    if constexpr (sim::ndim >= 3) {
      SimulationConfig invalid_x3;
      invalid_x3.nx1 = block::nx1;
      invalid_x3.nx2 = block::nx2;
      invalid_x3.nx3 = block::nx3 + 1;
      bool caught_invalid_x3 = false;
      try {
        Mesh mesh(invalid_x3, &parallel);
        (void)mesh;
      } catch (const std::runtime_error&) {
        caught_invalid_x3 = true;
      }
      passed = passed && caught_invalid_x3;
    }

    SimulationConfig valid;
    valid.nx1 = block::nx1;
    valid.nx2 = (sim::ndim >= 2) ? block::nx2 : 1;
    valid.nx3 = (sim::ndim >= 3) ? block::nx3 : 1;
    valid.max_steps = 0;
    valid.output_interval = 0;
    Mesh mesh(valid, &parallel);
    for (const MeshBlock& block : mesh.local_blocks()) {
      std::size_t local_index = 0;
      passed = passed && mesh.LookupLocalBlock(block.gid, &local_index);
      passed = passed && mesh.local_blocks().at(local_index).gid == block.gid;
    }
    std::size_t missing_index = 0;
    passed = passed && !mesh.LookupLocalBlock(-1, &missing_index);

    bool caught_invalid_view = false;
    try {
      (void)mesh.GetStateView(mesh.local_blocks().size());
    } catch (const std::out_of_range&) {
      caught_invalid_view = true;
    }
    passed = passed && caught_invalid_view;
    return passed;
  }

}  // namespace

bool RunSelfTests(const ParallelContext& parallel) {
  bool passed = true;

  {
    HydroState primitive{};
    primitive[ArrayIndex(hydro_index::idn)] = static_cast<Real>(1.0);
    primitive[ArrayIndex(hydro_index::iv1)] = static_cast<Real>(0.25);
    if constexpr (sim::ndim >= 2) {
      primitive[ArrayIndex(hydro_index::iv2)] = static_cast<Real>(-0.1);
    }
    if constexpr (sim::ndim >= 3) {
      primitive[ArrayIndex(hydro_index::iv3)] = static_cast<Real>(0.05);
    }
    primitive[ArrayIndex(hydro_index::ien)] = static_cast<Real>(1.5);
    const HydroState conserved = hydro::PrimitiveToConserved(primitive);
    const HydroState recovered = hydro::ConservedToPrimitive(conserved);
    for (int n = 0; n < sim::nvar; ++n) {
      passed = passed && NearlyEqual(primitive[ArrayIndex(n)], recovered[ArrayIndex(n)],
                                     static_cast<Real>(1.0e-9));
    }
  }

  {
    SimulationConfig config;
    config.nx1 = block::nx1;
    config.nx2 = (sim::ndim >= 2) ? block::nx2 : 1;
    config.nx3 = (sim::ndim >= 3) ? block::nx3 : 1;
    config.max_steps = 1;
    config.output_interval = 0;
    Mesh mesh(config, &parallel);
    boundary::ExchangeGhostZones(&mesh);
    const ConstStateView view = mesh.GetStateView(0);
    const int k_begin = (sim::ndim >= 3) ? sim::nghost : 0;
    const int j_begin = (sim::ndim >= 2) ? sim::nghost : 0;
    const int i_begin = sim::nghost;
    passed = passed &&
             (view(hydro_index::idn, k_begin, j_begin, i_begin) > static_cast<Real>(0.0));
  }

  const bool boundaries_passed = CheckPhysicalBoundaries(parallel);
  const bool indexing_passed = CheckBlockIndexing(parallel);
  const bool mesh_validation_passed = CheckMeshValidation(parallel);
  if (parallel.is_root() && (!boundaries_passed || !indexing_passed)) {
    std::cerr << "self-test detail: boundaries=" << boundaries_passed
              << " indexing=" << indexing_passed
              << " mesh_validation=" << mesh_validation_passed << '\n';
  }
  passed = passed && boundaries_passed && indexing_passed && mesh_validation_passed;

  if (parallel.is_root()) {
    std::cout << (passed ? "self-test: PASS" : "self-test: FAIL") << '\n';
  }
  return passed;
}
