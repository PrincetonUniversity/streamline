#include <iostream>

#include "decs.hpp"

#if DEBUG

void print_gamma() {
  std::cout << "gamma = " << eos::gamma << std::endl;
  std::cout << "gm1 = " << eos::gm1 << std::endl;
  std::cout << "inv_gamma = " << eos::inv_gamma << std::endl;
  std::cout << "inv_gm1 = " << eos::inv_gm1 << std::endl;
}

void print_sim() {
  std::cout << "ndim = " << sim::ndim << std::endl;
  std::cout << "nvar = " << sim::nvar << std::endl;
  std::cout << "nghost = " << sim::nghost << std::endl;
  std::cout << "nx1 = " << sim::nx1 << std::endl;
  std::cout << "nx2 = " << sim::nx2 << std::endl;
  std::cout << "nx1_nx2 = " << sim::nx1_nx2 << std::endl;
  std::cout << "nx2_nx1 = " << sim::nx2_nx1 << std::endl;
  std::cout << "x1max = " << sim::x1max << std::endl;
  std::cout << "x1min = " << sim::x1min << std::endl;
  std::cout << "x2max = " << sim::x2max << std::endl;
  std::cout << "x2min = " << sim::x2min << std::endl;
  std::cout << "dx1 = " << sim::dx1 << std::endl;
  std::cout << "dx2 = " << sim::dx2 << std::endl;
  std::cout << "dx1i = " << sim::dx1i << std::endl;
  std::cout << "dx2i = " << sim::dx2i << std::endl;
}

void print_block() {
  std::cout << "nvar = " << block::nvar << std::endl;
  std::cout << "nghost = " << block::nghost << std::endl;
  std::cout << "nx1 = " << block::nx1 << std::endl;
  std::cout << "nx2 = " << block::nx2 << std::endl;
}

#endif  // DEBUG

class MeshBlock {
 public:
  const unsigned int index, log_loc1, log_loc2;
  const Real x1min, x1max, x2min, x2max;
  const Mesh* pmy_mesh;
  MeshBlock();
  ~MeshBlock();

 private:
};

class Mesh {
 public:
  Mesh();
  ~Mesh();

 private:
};

int main(int argc, char** argv) {
  // print_gamma();
  return 0;
}
