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

  void WriteMesh(const Mesh& mesh, const std::string& prefix, int output_index);

}  // namespace io

#endif  // IO_HPP
