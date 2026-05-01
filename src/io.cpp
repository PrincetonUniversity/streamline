#include "io.hpp"

#include <cstdio>
#include <string>
#include <vector>

#include <hdf5.h>

#include "mesh.hpp"

namespace {

void WriteScalarAttribute(hid_t object, const char* name, const int value) {
  const hid_t dataspace = H5Screate(H5S_SCALAR);
  const hid_t attribute = H5Acreate2(object, name, H5T_NATIVE_INT, dataspace, H5P_DEFAULT, H5P_DEFAULT);
  H5Awrite(attribute, H5T_NATIVE_INT, &value);
  H5Aclose(attribute);
  H5Sclose(dataspace);
}

void WriteScalarAttribute(hid_t object, const char* name, const Real value) {
  const hid_t dataspace = H5Screate(H5S_SCALAR);
  const hid_t attribute =
      H5Acreate2(object, name, H5T_NATIVE_DOUBLE, dataspace, H5P_DEFAULT, H5P_DEFAULT);
  H5Awrite(attribute, H5T_NATIVE_DOUBLE, &value);
  H5Aclose(attribute);
  H5Sclose(dataspace);
}

void WriteStringAttribute(hid_t object, const char* name, const std::string& value) {
  const hid_t datatype = H5Tcopy(H5T_C_S1);
  H5Tset_size(datatype, value.size());
  const hid_t dataspace = H5Screate(H5S_SCALAR);
  const hid_t attribute = H5Acreate2(object, name, datatype, dataspace, H5P_DEFAULT, H5P_DEFAULT);
  H5Awrite(attribute, datatype, value.c_str());
  H5Aclose(attribute);
  H5Sclose(dataspace);
  H5Tclose(datatype);
}

}  // namespace

namespace io {

void WriteMesh(const Mesh& mesh, const std::string& prefix, const int output_index) {
  char filename[256];
  std::snprintf(filename, sizeof(filename), "%s_rank%04d_out%04d.h5", prefix.c_str(),
                mesh.parallel().rank(), output_index);
  const hid_t file = H5Fcreate(filename, H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT);

  WriteScalarAttribute(file, "stream_dim", sim::ndim);
  WriteScalarAttribute(file, "nvar", sim::nvar);
  WriteScalarAttribute(file, "step", mesh.step());
  WriteScalarAttribute(file, "time", mesh.time());
  WriteScalarAttribute(file, "rank", mesh.parallel().rank());
  WriteScalarAttribute(file, "nranks", mesh.parallel().size());
  WriteStringAttribute(file, "problem", ToString(mesh.config().problem));

  const hid_t blocks_group = H5Gcreate2(file, "/blocks", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  int local_counter = 0;
  for (const MeshBlock& local_block : mesh.local_blocks()) {
    char group_name[64];
    std::snprintf(group_name, sizeof(group_name), "block_%04d", local_counter++);
    const hid_t block_group =
        H5Gcreate2(blocks_group, group_name, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);

    WriteScalarAttribute(block_group, "gid", local_block.gid);
    WriteScalarAttribute(block_group, "logical_i", local_block.logical[0]);
    WriteScalarAttribute(block_group, "logical_j", local_block.logical[1]);
    WriteScalarAttribute(block_group, "logical_k", local_block.logical[2]);
    WriteScalarAttribute(block_group, "x1min", local_block.lower[0]);
    WriteScalarAttribute(block_group, "x1max", local_block.upper[0]);
    WriteScalarAttribute(block_group, "x2min", local_block.lower[1]);
    WriteScalarAttribute(block_group, "x2max", local_block.upper[1]);
    WriteScalarAttribute(block_group, "x3min", local_block.lower[2]);
    WriteScalarAttribute(block_group, "x3max", local_block.upper[2]);

    hsize_t dims[4] = {static_cast<hsize_t>(sim::nvar), static_cast<hsize_t>(::block::total_nx3),
                       static_cast<hsize_t>(::block::total_nx2), static_cast<hsize_t>(::block::total_nx1)};
    const hid_t dataspace = H5Screate_simple(4, dims, nullptr);
    const hid_t dataset =
        H5Dcreate2(block_group, "conserved", H5T_NATIVE_DOUBLE, dataspace, H5P_DEFAULT,
                   H5P_DEFAULT, H5P_DEFAULT);
    H5Dwrite(dataset, H5T_NATIVE_DOUBLE, H5S_ALL, H5S_ALL, H5P_DEFAULT,
             local_block.conserved.data());
    H5Dclose(dataset);
    H5Sclose(dataspace);
    H5Gclose(block_group);
  }
  H5Gclose(blocks_group);
  H5Fclose(file);
}

}  // namespace io
