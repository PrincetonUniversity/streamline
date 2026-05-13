/**
 * @file io.hpp
 * @brief Parallel output helpers for mesh snapshots.
 */

#ifndef IO_HPP
#define IO_HPP

#include <string>

#include "decs.hpp"

class Mesh;

/**
 * @brief HDF5 output routines.
 */
namespace io {

  /**
   * @brief Write one mesh snapshot to an HDF5 file.
   * @param mesh Mesh whose metadata and local conserved states will be written.
   * @param prefix Output filename prefix.
   * @param output_index Zero-based output sequence number.
   */
  void WriteMesh(const Mesh& mesh, const std::string& prefix, int output_index);

}  // namespace io

#endif  // IO_HPP
