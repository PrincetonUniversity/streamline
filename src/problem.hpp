#ifndef PROBLEM_HPP
#define PROBLEM_HPP

#include "decs.hpp"
#include "hydro.hpp"

namespace problem {

void InitializeBlock(const SimulationConfig& config, MeshBlock* block);

}  // namespace problem

#endif  // PROBLEM_HPP
