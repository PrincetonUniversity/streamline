/**
 * @file boundary.cpp
 * @brief Ghost-zone packing, physical boundary fill, and MPI exchange implementation.
 */

#include "boundary.hpp"

#include <mpi.h>

#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "decs.hpp"
#include "hydro.hpp"
#include "mesh.hpp"
#include "problem.hpp"

namespace {

  /** @brief Distinct MPI message tags for each block face orientation. */
  constexpr std::array<int, 6> kFaceTags = {10, 11, 12, 13, 14, 15};

  int FacePlaneSize(Face face);

  void CheckMpi(const int error_code, const char* operation) {
    if (error_code == MPI_SUCCESS) {
      return;
    }
    std::array<char, MPI_MAX_ERROR_STRING> message{};
    int message_length = 0;
    MPI_Error_string(error_code, message.data(), &message_length);
    throw std::runtime_error(
        std::string(operation) + " failed: " +
        std::string(message.data(), static_cast<std::size_t>(message_length)));
  }

  [[nodiscard]] std::size_t FaceBufferSize(const Face face) {
    return static_cast<std::size_t>(sim::nvar) *
           static_cast<std::size_t>(FacePlaneSize(face));
  }

  /**
   * @brief Metadata and buffers for one pending remote ghost-zone exchange.
   */
  struct PendingExchange {
    /** @brief Block whose ghost cells will be updated. */
    MeshBlock* block = nullptr;
    /** @brief Destination face on the block. */
    Face face = static_cast<Face>(0);
    /** @brief Packed active-zone data to send to the neighbor. */
    std::vector<Real> send_buffer;
    /** @brief Receive buffer sized for one ghost-zone plane. */
    std::vector<Real> recv_buffer;
    /** @brief Outstanding receive request handle. */
    MPI_Request recv_request = MPI_REQUEST_NULL;  // NOLINT(bugprone-casting-through-void)
    /** @brief Outstanding send request handle. */
    MPI_Request send_request = MPI_REQUEST_NULL;  // NOLINT(bugprone-casting-through-void)
  };

  /**
   * @brief Return the logical coordinates of the block adjacent to one face.
   * @param logical Logical coordinates of the current block.
   * @param face Face whose neighbor is requested.
   * @return Neighbor logical coordinates before periodic wrapping.
   */
  std::array<int, 3> NeighborLogical(const std::array<int, 3>& logical, const Face face) {
    std::array<int, 3> neighbor = logical;
    const int dim = FaceDimension(face);
    neighbor[ArrayIndex(dim)] += FaceIsUpper(face) ? 1 : -1;
    return neighbor;
  }

  /**
   * @brief Return the configured physical boundary type for one face.
   * @param config Simulation configuration.
   * @param face Boundary face of interest.
   * @return Boundary condition configured for that face.
   */
  BoundaryType BoundaryForFace(const SimulationConfig& config, const Face face) {
    const int dim = FaceDimension(face);
    return FaceIsUpper(face) ? config.boundaries.upper[ArrayIndex(dim)]
                             : config.boundaries.lower[ArrayIndex(dim)];
  }

  /**
   * @brief Compute the number of ghost-zone cells stored on one face plane.
   * @param face Face whose plane size is requested.
   * @return Count of cell entries per state component.
   */
  int FacePlaneSize(const Face face) {
    if (FaceDimension(face) == 0) {
      return sim::nghost * block::total_nx2 * block::total_nx3;
    }
    if (FaceDimension(face) == 1) {
      return sim::nghost * block::nx1 * block::total_nx3;
    }
    return sim::nghost * block::nx1 * block::nx2;
  }

  /**
   * @brief Pack interior data adjacent to one face into a linear send buffer.
   * @param block Source block.
   * @param face Face whose adjacent active cells are packed.
   * @param buffer Output linear buffer sized and filled in state-major order.
   */
  void PackFace(const MeshBlock& block, const Face face, std::vector<Real>* buffer) {
    const std::size_t expected_size = FaceBufferSize(face);
    buffer->assign(expected_size, static_cast<Real>(0.0));
    std::size_t cursor = 0;
    const int i_inner_begin = sim::nghost;
    const int i_inner_end = sim::nghost + ::block::nx1;
    const int j_inner_begin = (sim::ndim >= 2) ? sim::nghost : 0;
    const int j_inner_end = (sim::ndim >= 2) ? sim::nghost + ::block::nx2 : 1;
    const int k_inner_begin = (sim::ndim >= 3) ? sim::nghost : 0;
    const int k_inner_end = (sim::ndim >= 3) ? sim::nghost + ::block::nx3 : 1;

    for (int n = 0; n < sim::nvar; ++n) {
      if (FaceDimension(face) == 0) {
        const int i0 = FaceIsUpper(face) ? (i_inner_end - sim::nghost) : i_inner_begin;
        for (int k = 0; k < ::block::total_nx3; ++k) {
          for (int j = 0; j < ::block::total_nx2; ++j) {
            for (int offset = 0; offset < sim::nghost; ++offset) {
              const int i = i0 + offset;
              if (cursor >= expected_size) {
                throw std::runtime_error("PackFace buffer overflow");
              }
              (*buffer)[cursor++] = block.conserved(n, k, j, i);
            }
          }
        }
      } else if (FaceDimension(face) == 1) {
        const int j0 = FaceIsUpper(face) ? (j_inner_end - sim::nghost) : j_inner_begin;
        for (int k = 0; k < ::block::total_nx3; ++k) {
          for (int offset = 0; offset < sim::nghost; ++offset) {
            const int j = j0 + offset;
            for (int i = i_inner_begin; i < i_inner_end; ++i) {
              if (cursor >= expected_size) {
                throw std::runtime_error("PackFace buffer overflow");
              }
              (*buffer)[cursor++] = block.conserved(n, k, j, i);
            }
          }
        }
      } else {
        const int k0 = FaceIsUpper(face) ? (k_inner_end - sim::nghost) : k_inner_begin;
        for (int offset = 0; offset < sim::nghost; ++offset) {
          const int k = k0 + offset;
          for (int j = j_inner_begin; j < j_inner_end; ++j) {
            for (int i = i_inner_begin; i < i_inner_end; ++i) {
              if (cursor >= expected_size) {
                throw std::runtime_error("PackFace buffer overflow");
              }
              (*buffer)[cursor++] = block.conserved(n, k, j, i);
            }
          }
        }
      }
    }
    if (cursor != expected_size) {
      throw std::runtime_error("PackFace wrote an unexpected number of elements");
    }
  }

  /**
   * @brief Unpack a linear receive buffer into one face's ghost zones.
   * @param block Destination block.
   * @param face Face whose ghost cells are updated.
   * @param buffer Received linear data in the order produced by `PackFace`.
   */
  void UnpackFace(MeshBlock* block, const Face face, const std::vector<Real>& buffer) {
    const std::size_t expected_size = FaceBufferSize(face);
    if (buffer.size() != expected_size) {
      throw std::runtime_error("UnpackFace received an unexpected buffer size");
    }
    std::size_t cursor = 0;
    const int i_inner_begin = sim::nghost;
    const int i_inner_end = sim::nghost + ::block::nx1;
    const int j_inner_begin = (sim::ndim >= 2) ? sim::nghost : 0;
    const int j_inner_end = (sim::ndim >= 2) ? sim::nghost + ::block::nx2 : 1;
    const int k_inner_begin = (sim::ndim >= 3) ? sim::nghost : 0;
    const int k_inner_end = (sim::ndim >= 3) ? sim::nghost + ::block::nx3 : 1;

    for (int n = 0; n < sim::nvar; ++n) {
      if (FaceDimension(face) == 0) {
        const int i0 = FaceIsUpper(face) ? i_inner_end : 0;
        for (int k = 0; k < ::block::total_nx3; ++k) {
          for (int j = 0; j < ::block::total_nx2; ++j) {
            for (int offset = 0; offset < sim::nghost; ++offset) {
              if (cursor >= expected_size) {
                throw std::runtime_error("UnpackFace buffer overflow");
              }
              block->conserved(n, k, j, i0 + offset) = buffer[cursor++];
            }
          }
        }
      } else if (FaceDimension(face) == 1) {
        const int j0 = FaceIsUpper(face) ? j_inner_end : 0;
        for (int k = 0; k < ::block::total_nx3; ++k) {
          for (int offset = 0; offset < sim::nghost; ++offset) {
            for (int i = i_inner_begin; i < i_inner_end; ++i) {
              if (cursor >= expected_size) {
                throw std::runtime_error("UnpackFace buffer overflow");
              }
              block->conserved(n, k, j0 + offset, i) = buffer[cursor++];
            }
          }
        }
      } else {
        const int k0 = FaceIsUpper(face) ? k_inner_end : 0;
        for (int offset = 0; offset < sim::nghost; ++offset) {
          for (int j = j_inner_begin; j < j_inner_end; ++j) {
            for (int i = i_inner_begin; i < i_inner_end; ++i) {
              if (cursor >= expected_size) {
                throw std::runtime_error("UnpackFace buffer overflow");
              }
              block->conserved(n, k0 + offset, j, i) = buffer[cursor++];
            }
          }
        }
      }
    }
    if (cursor != expected_size) {
      throw std::runtime_error("UnpackFace consumed an unexpected number of elements");
    }
  }

}  // namespace

int FaceDimension(const Face face) {
  const int value = static_cast<int>(face);
  return value / 2;
}

bool FaceIsUpper(const Face face) { return static_cast<int>(face) % 2 == 1; }

Face OppositeFace(const Face face) {
  return FaceIsUpper(face) ? static_cast<Face>(static_cast<int>(face) - 1)
                           : static_cast<Face>(static_cast<int>(face) + 1);
}

namespace boundary {

  /**
   * @brief Fill ghost zones on a physical domain boundary.
   * @param block Block whose ghost cells are modified.
   * @param face Exterior face being filled.
   * @param type Physical boundary condition to apply.
   */
  void FillPhysicalBoundary(MeshBlock* block, const Face face, const BoundaryType type) {
    const int dim = FaceDimension(face);
    const bool upper = FaceIsUpper(face);
    const int i_inner_begin = sim::nghost;
    const int i_inner_end = sim::nghost + ::block::nx1;
    const int j_inner_begin = (sim::ndim >= 2) ? sim::nghost : 0;
    const int j_inner_end = (sim::ndim >= 2) ? sim::nghost + ::block::nx2 : 1;
    const int k_inner_begin = (sim::ndim >= 3) ? sim::nghost : 0;
    const int k_inner_end = (sim::ndim >= 3) ? sim::nghost + ::block::nx3 : 1;
    const auto boundary_source = [upper, type](const int inner_begin, const int inner_end,
                                               const int offset) {
      if (type == BoundaryType::outflow) {
        return upper ? inner_end - 1 : inner_begin;
      }
      return upper ? inner_end - 1 - offset : inner_begin + sim::nghost - 1 - offset;
    };

    for (int n = 0; n < sim::nvar; ++n) {
      if (dim == 0) {
        for (int k = 0; k < ::block::total_nx3; ++k) {
          for (int j = 0; j < ::block::total_nx2; ++j) {
            for (int offset = 0; offset < sim::nghost; ++offset) {
              const int dest = upper ? (i_inner_end + offset) : offset;
              if (upper && (i_inner_end - 1 - offset) < i_inner_begin) {
                throw std::runtime_error("reflecting x1 boundary source index underflow");
              }
              const int src = boundary_source(i_inner_begin, i_inner_end, offset);
              block->conserved(n, k, j, dest) = block->conserved(n, k, j, src);
              if (type == BoundaryType::reflecting &&
                  n == hydro_index::MomentumIndex(dim)) {
                block->conserved(n, k, j, dest) = -block->conserved(n, k, j, src);
              }
            }
          }
        }
      } else if (dim == 1) {
        for (int k = 0; k < ::block::total_nx3; ++k) {
          for (int offset = 0; offset < sim::nghost; ++offset) {
            const int dest = upper ? (j_inner_end + offset) : offset;
            if (upper && (j_inner_end - 1 - offset) < j_inner_begin) {
              throw std::runtime_error("reflecting x2 boundary source index underflow");
            }
            const int src = boundary_source(j_inner_begin, j_inner_end, offset);
            for (int i = i_inner_begin; i < i_inner_end; ++i) {
              block->conserved(n, k, dest, i) = block->conserved(n, k, src, i);
              if (type == BoundaryType::reflecting &&
                  n == hydro_index::MomentumIndex(dim)) {
                block->conserved(n, k, dest, i) = -block->conserved(n, k, src, i);
              }
            }
          }
        }
      } else if constexpr (sim::ndim >= 3) {
        for (int offset = 0; offset < sim::nghost; ++offset) {
          const int dest = upper ? (k_inner_end + offset) : offset;
          if (upper && (k_inner_end - 1 - offset) < k_inner_begin) {
            throw std::runtime_error("reflecting x3 boundary source index underflow");
          }
          const int src = boundary_source(k_inner_begin, k_inner_end, offset);
          for (int j = j_inner_begin; j < j_inner_end; ++j) {
            for (int i = i_inner_begin; i < i_inner_end; ++i) {
              block->conserved(n, dest, j, i) = block->conserved(n, src, j, i);
              if (type == BoundaryType::reflecting &&
                  n == hydro_index::MomentumIndex(dim)) {
                block->conserved(n, dest, j, i) = -block->conserved(n, src, j, i);
              }
            }
          }
        }
      }
    }
  }

  /**
   * @brief Copy ghost-zone data from a neighbor block on the same rank.
   * @param destination Block receiving ghost values.
   * @param face Destination face to fill.
   * @param source Neighbor block providing adjacent active-zone values.
   */
  void CopyLocalNeighbor(MeshBlock* destination, const Face face,
                         const MeshBlock& source) {
    std::vector<Real> buffer;
    PackFace(source, OppositeFace(face), &buffer);
    UnpackFace(destination, face, buffer);
  }

  /**
   * @brief Exchange ghost-zone data for every local block in the mesh.
   * @param mesh Mesh whose local blocks are synchronized across local and remote
   * neighbors.
   */
  void ExchangeGhostZones(Mesh* mesh) {
    std::vector<PendingExchange> pending;
    for (MeshBlock& block : mesh->local_blocks()) {
      for (int face_value = 0; face_value < 2 * sim::ndim; ++face_value) {
        const Face face = static_cast<Face>(face_value);
        std::array<int, 3> neighbor = NeighborLogical(block.logical, face);
        const int dim = FaceDimension(face);
        const BoundaryType boundary_type = BoundaryForFace(mesh->config(), face);

        const bool wrapped_lower = neighbor[ArrayIndex(dim)] < 0;
        const bool wrapped_upper =
            neighbor[ArrayIndex(dim)] >= mesh->block_counts()[ArrayIndex(dim)];
        if (wrapped_lower || wrapped_upper) {
          if (boundary_type == BoundaryType::periodic) {
            neighbor[ArrayIndex(dim)] =
                (neighbor[ArrayIndex(dim)] + mesh->block_counts()[ArrayIndex(dim)]) %
                mesh->block_counts()[ArrayIndex(dim)];
          } else {
            if (problem::FillBoundary(mesh->config(), &block, face, boundary_type,
                                      mesh->time())) {
              continue;
            }
            FillPhysicalBoundary(&block, face, boundary_type);
            continue;
          }
        }

        const int neighbor_gid = mesh->GlobalIdOfBlock(neighbor);
        std::size_t local_index = 0;
        if (mesh->LookupLocalBlock(neighbor_gid, &local_index)) {
          CopyLocalNeighbor(&block, face, mesh->local_blocks()[local_index]);
          continue;
        }

        pending.emplace_back();
        PendingExchange& exchange = pending.back();
        exchange.block = &block;
        exchange.face = face;
        exchange.recv_buffer.resize(static_cast<std::size_t>(sim::nvar) *
                                    static_cast<std::size_t>(FacePlaneSize(face)));
        PackFace(block, face, &exchange.send_buffer);
        const int neighbor_rank = mesh->BlockOwner(neighbor_gid);
        // OpenMPI predefined-handle macros trigger this warning inside third-party
        // headers. NOLINTBEGIN(bugprone-casting-through-void)
        CheckMpi(
            MPI_Irecv(exchange.recv_buffer.data(),
                      static_cast<int>(exchange.recv_buffer.size()), MPI_DOUBLE,
                      neighbor_rank,
                      (neighbor_gid * 100) +
                          kFaceTags[ArrayIndex(static_cast<int>(OppositeFace(face)))],
                      MPI_COMM_WORLD, &exchange.recv_request),
            "MPI_Irecv");
        CheckMpi(MPI_Isend(exchange.send_buffer.data(),
                           static_cast<int>(exchange.send_buffer.size()), MPI_DOUBLE,
                           neighbor_rank,
                           (block.gid * 100) + kFaceTags[ArrayIndex(face_value)],
                           MPI_COMM_WORLD, &exchange.send_request),
                 "MPI_Isend");
        // NOLINTEND(bugprone-casting-through-void)
      }
    }

    for (PendingExchange& exchange : pending) {
      CheckMpi(MPI_Wait(&exchange.recv_request, MPI_STATUS_IGNORE), "MPI_Wait(recv)");
      CheckMpi(MPI_Wait(&exchange.send_request, MPI_STATUS_IGNORE), "MPI_Wait(send)");
      UnpackFace(exchange.block, exchange.face, exchange.recv_buffer);
    }
  }

}  // namespace boundary
