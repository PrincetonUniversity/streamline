#ifndef IO_HPP
#define IO_HPP

#include <string>

#include "decs.hpp"

namespace io {

void WriteMesh(const Mesh& mesh, const std::string& prefix, int output_index);

}  // namespace io

#endif  // IO_HPP
