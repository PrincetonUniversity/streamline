#ifndef PARALLEL_HPP
#define PARALLEL_HPP

#include <mpi.h>

#include "decs.hpp"

class ParallelContext {
 public:
  ParallelContext(int* argc, char*** argv);
  ~ParallelContext();

  int rank() const { return rank_; }
  int size() const { return size_; }
  bool is_root() const { return rank_ == 0; }
  MPI_Comm comm() const { return MPI_COMM_WORLD; }

  void Barrier() const;
  Real Min(Real value) const;
  Real Max(Real value) const;
  double WallTime() const;

 private:
  bool owns_mpi_ = false;
  int rank_ = 0;
  int size_ = 1;
};

#endif  // PARALLEL_HPP
