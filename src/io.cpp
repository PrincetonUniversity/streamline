/**
 * @file io.cpp
 * @brief Parallel HDF5 output implementation for mesh snapshots.
 */

#include "io.hpp"

#include <array>
#include <cstdio>
#include <stdexcept>
#include <string>

#include "decs.hpp"
#include "hydro.hpp"
#include "mesh.hpp"
#include "parallel.hpp"
#include "problem.hpp"

// HDF5 public macros expand through initialization helpers that clang-tidy misattributes.
// NOLINTBEGIN(misc-include-cleaner,readability-simplify-boolean-expr,modernize-avoid-c-arrays,bugprone-casting-through-void)
#include <hdf5.h>

namespace {

  [[nodiscard]] hid_t CheckedHid(const hid_t id, const char* operation) {
    if (id < 0) {
      throw std::runtime_error(std::string(operation) + " failed");
    }
    return id;
  }

  void CheckedHerr(const herr_t status, const char* operation) {
    if (status < 0) {
      throw std::runtime_error(std::string(operation) + " failed");
    }
  }

  /**
   * @brief Write an integer scalar attribute to an HDF5 object.
   * @param object HDF5 object handle.
   * @param name Attribute name.
   * @param value Integer value to store.
   */
  void WriteScalarAttribute(hid_t object, const char* name, const int value) {
    const hid_t dataspace = CheckedHid(H5Screate(H5S_SCALAR), "H5Screate(scalar int)");
    const hid_t attribute = CheckedHid(
        H5Acreate2(object, name, H5T_NATIVE_INT, dataspace, H5P_DEFAULT, H5P_DEFAULT),
        "H5Acreate2(int)");
    CheckedHerr(H5Awrite(attribute, H5T_NATIVE_INT, &value), "H5Awrite(int)");
    CheckedHerr(H5Aclose(attribute), "H5Aclose(int)");
    CheckedHerr(H5Sclose(dataspace), "H5Sclose(scalar int)");
  }

  /**
   * @brief Write a floating-point scalar attribute to an HDF5 object.
   * @param object HDF5 object handle.
   * @param name Attribute name.
   * @param value Scalar value to store.
   */
  void WriteScalarAttribute(hid_t object, const char* name, const Real value) {
    const hid_t dataspace = CheckedHid(H5Screate(H5S_SCALAR), "H5Screate(scalar real)");
    const hid_t attribute = CheckedHid(
        H5Acreate2(object, name, H5T_NATIVE_DOUBLE, dataspace, H5P_DEFAULT, H5P_DEFAULT),
        "H5Acreate2(real)");
    CheckedHerr(H5Awrite(attribute, H5T_NATIVE_DOUBLE, &value), "H5Awrite(real)");
    CheckedHerr(H5Aclose(attribute), "H5Aclose(real)");
    CheckedHerr(H5Sclose(dataspace), "H5Sclose(scalar real)");
  }

  /**
   * @brief Write a string scalar attribute to an HDF5 object.
   * @param object HDF5 object handle.
   * @param name Attribute name.
   * @param value String value to store.
   */
  void WriteStringAttribute(hid_t object, const char* name, const std::string& value) {
    const hid_t datatype = CheckedHid(H5Tcopy(H5T_C_S1), "H5Tcopy(string)");
    CheckedHerr(H5Tset_size(datatype, value.size()), "H5Tset_size");
    const hid_t dataspace = CheckedHid(H5Screate(H5S_SCALAR), "H5Screate(string)");
    const hid_t attribute = CheckedHid(
        H5Acreate2(object, name, datatype, dataspace, H5P_DEFAULT, H5P_DEFAULT),
        "H5Acreate2(string)");
    CheckedHerr(H5Awrite(attribute, datatype, value.c_str()), "H5Awrite(string)");
    CheckedHerr(H5Aclose(attribute), "H5Aclose(string)");
    CheckedHerr(H5Sclose(dataspace), "H5Sclose(string)");
    CheckedHerr(H5Tclose(datatype), "H5Tclose(string)");
  }

  /**
   * @brief Compute global cell widths from the mesh configuration.
   * @param mesh Mesh providing domain bounds and global extents.
   * @return Cell spacing along each coordinate direction.
   */
  std::array<Real, 3> ComputeCellSpacing(const Mesh& mesh) {
    const SimulationConfig& config = mesh.config();
    return {
        (config.x1max - config.x1min) / static_cast<Real>(config.nx1),
        (sim::ndim >= 2) ? (config.x2max - config.x2min) / static_cast<Real>(config.nx2)
                         : static_cast<Real>(1.0),
        (sim::ndim >= 3) ? (config.x3max - config.x3min) / static_cast<Real>(config.nx3)
                         : static_cast<Real>(1.0)};
  }

  /**
   * @brief Compute the physical lower corner of a logical block.
   * @param mesh Mesh providing domain bounds.
   * @param logical Logical block coordinates.
   * @param dx Global cell spacing.
   * @return Lower physical coordinates of the block.
   */
  std::array<Real, 3> ComputeBlockLower(const Mesh& mesh,
                                        const std::array<int, 3>& logical,
                                        const std::array<Real, 3>& dx) {
    const SimulationConfig& config = mesh.config();
    return {config.x1min + (dx[0] * static_cast<Real>(logical[0] * ::block::nx1)),
            config.x2min + (dx[1] * static_cast<Real>(logical[1] * ::block::nx2)),
            config.x3min + (dx[2] * static_cast<Real>(logical[2] * ::block::nx3))};
  }

  /**
   * @brief Compute the physical upper corner of a block from its lower corner.
   * @param lower Block lower physical coordinates.
   * @param dx Global cell spacing.
   * @return Upper physical coordinates of the block.
   */
  std::array<Real, 3> ComputeBlockUpper(const std::array<Real, 3>& lower,
                                        const std::array<Real, 3>& dx) {
    return {lower[0] + (dx[0] * static_cast<Real>(::block::nx1)),
            lower[1] + (dx[1] * static_cast<Real>(::block::nx2)),
            lower[2] + (dx[2] * static_cast<Real>(::block::nx3))};
  }

  /**
   * @brief Attach logical-index and coordinate metadata to one block group.
   * @param block_group HDF5 group representing the block.
   * @param gid Global block identifier.
   * @param logical Logical block coordinates.
   * @param lower Lower physical coordinates.
   * @param upper Upper physical coordinates.
   */
  void WriteBlockMetadata(hid_t block_group, const int gid,
                          const std::array<int, 3>& logical,
                          const std::array<Real, 3>& lower,
                          const std::array<Real, 3>& upper) {
    WriteScalarAttribute(block_group, "gid", gid);
    WriteScalarAttribute(block_group, "logical_i", logical[0]);
    WriteScalarAttribute(block_group, "logical_j", logical[1]);
    WriteScalarAttribute(block_group, "logical_k", logical[2]);
    WriteScalarAttribute(block_group, "x1min", lower[0]);
    WriteScalarAttribute(block_group, "x1max", upper[0]);
    WriteScalarAttribute(block_group, "x2min", lower[1]);
    WriteScalarAttribute(block_group, "x2max", upper[1]);
    WriteScalarAttribute(block_group, "x3min", lower[2]);
    WriteScalarAttribute(block_group, "x3max", upper[2]);
  }

}  // namespace

namespace io {

  /**
   * @brief Write a distributed mesh snapshot to an HDF5 file.
   * @param mesh Mesh whose metadata and conserved states are written collectively.
   * @param prefix Output filename prefix.
   * @param output_index Output sequence number appended to the filename.
   */
  void WriteMesh(const Mesh& mesh, const std::string& prefix, const int output_index) {
    std::array<char, 256> filename{};
    std::snprintf(filename.data(), filename.size(), "%s_out%04d.h5", prefix.c_str(),
                  output_index);

    const hid_t file_access =
        CheckedHid(H5Pcreate(H5P_FILE_ACCESS), "H5Pcreate(file access)");
    CheckedHerr(H5Pset_fapl_mpio(file_access, ParallelContext::comm(), MPI_INFO_NULL),
                "H5Pset_fapl_mpio");
    CheckedHerr(H5Pset_all_coll_metadata_ops(file_access, true),
                "H5Pset_all_coll_metadata_ops");
    CheckedHerr(H5Pset_coll_metadata_write(file_access, true),
                "H5Pset_coll_metadata_write");

    ParallelContext::Barrier();
    const hid_t file = CheckedHid(
        H5Fcreate(filename.data(), H5F_ACC_TRUNC, H5P_DEFAULT, file_access), "H5Fcreate");
    CheckedHerr(H5Pclose(file_access), "H5Pclose(file access)");

    WriteScalarAttribute(file, "stream_dim", sim::ndim);
    WriteScalarAttribute(file, "nvar", sim::nvar);
    WriteScalarAttribute(file, "step", mesh.step());
    WriteScalarAttribute(file, "time", mesh.time());
    WriteScalarAttribute(file, "nranks", mesh.parallel().size());
    WriteStringAttribute(file, "problem", problem::Name());
    WriteStringAttribute(file, "flux", hydro::FluxName());
    WriteStringAttribute(file, "block_index_scheme",
                         block_index::Name(block_index::scheme));

    const hid_t blocks_group =
        CheckedHid(H5Gcreate2(file, "/blocks", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT),
                   "H5Gcreate2(/blocks)");
    const hid_t dataset_xfer =
        CheckedHid(H5Pcreate(H5P_DATASET_XFER), "H5Pcreate(dataset xfer)");
    CheckedHerr(H5Pset_dxpl_mpio(dataset_xfer, H5FD_MPIO_COLLECTIVE), "H5Pset_dxpl_mpio");

    const std::array<Real, 3> dx = ComputeCellSpacing(mesh);
    std::array<hsize_t, 4> dims = {static_cast<hsize_t>(sim::nvar),
                                   static_cast<hsize_t>(::block::total_nx3),
                                   static_cast<hsize_t>(::block::total_nx2),
                                   static_cast<hsize_t>(::block::total_nx1)};

    for (int bk = 0; bk < mesh.block_counts()[2]; ++bk) {
      for (int bj = 0; bj < mesh.block_counts()[1]; ++bj) {
        for (int bi = 0; bi < mesh.block_counts()[0]; ++bi) {
          const std::array<int, 3> logical{bi, bj, bk};
          const int gid = mesh.GlobalIdOfBlock(logical);
          const std::array<Real, 3> lower = ComputeBlockLower(mesh, logical, dx);
          const std::array<Real, 3> upper = ComputeBlockUpper(lower, dx);

          std::array<char, 64> group_name{};
          std::snprintf(group_name.data(), group_name.size(), "block_%04d", gid);
          const hid_t block_group =
              CheckedHid(H5Gcreate2(blocks_group, group_name.data(), H5P_DEFAULT,
                                    H5P_DEFAULT, H5P_DEFAULT),
                         "H5Gcreate2(block)");
          WriteBlockMetadata(block_group, gid, logical, lower, upper);

          const hid_t dataspace =
              CheckedHid(H5Screate_simple(4, dims.data(), nullptr), "H5Screate_simple");
          const hid_t dataset =
              CheckedHid(H5Dcreate2(block_group, "conserved", H5T_NATIVE_DOUBLE,
                                    dataspace, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT),
                         "H5Dcreate2(conserved)");

          std::size_t local_index = 0;
          const bool has_local_block = mesh.LookupLocalBlock(gid, &local_index);
          const void* buffer = has_local_block
                                   ? mesh.local_blocks().at(local_index).conserved.data()
                                   : nullptr;

          hid_t file_space = CheckedHid(H5Dget_space(dataset), "H5Dget_space");
          hid_t mem_space = CheckedHid(H5Screate_simple(4, dims.data(), nullptr),
                                       "H5Screate_simple(mem)");
          if (has_local_block) {
            CheckedHerr(H5Sselect_all(file_space), "H5Sselect_all(file)");
            CheckedHerr(H5Sselect_all(mem_space), "H5Sselect_all(mem)");
          } else {
            CheckedHerr(H5Sselect_none(file_space), "H5Sselect_none(file)");
            CheckedHerr(H5Sselect_none(mem_space), "H5Sselect_none(mem)");
          }
          CheckedHerr(H5Dwrite(dataset, H5T_NATIVE_DOUBLE, mem_space, file_space,
                               dataset_xfer, buffer),
                      "H5Dwrite");

          CheckedHerr(H5Sclose(mem_space), "H5Sclose(mem)");
          CheckedHerr(H5Sclose(file_space), "H5Sclose(file)");
          CheckedHerr(H5Dclose(dataset), "H5Dclose");
          CheckedHerr(H5Sclose(dataspace), "H5Sclose(dataspace)");
          CheckedHerr(H5Gclose(block_group), "H5Gclose(block)");
        }
      }
    }

    CheckedHerr(H5Pclose(dataset_xfer), "H5Pclose(dataset xfer)");
    CheckedHerr(H5Gclose(blocks_group), "H5Gclose(/blocks)");
    ParallelContext::Barrier();
    CheckedHerr(H5Fclose(file), "H5Fclose");
  }

}  // namespace io

// NOLINTEND(misc-include-cleaner,readability-simplify-boolean-expr,modernize-avoid-c-arrays,bugprone-casting-through-void)
