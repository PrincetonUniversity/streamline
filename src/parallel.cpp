#include "parallel.hpp"

ParallelContext::ParallelContext(int* argc, char*** argv) {
  int initialized = 0;
  MPI_Initialized(&initialized);
  if (initialized == 0) {
    MPI_Init(argc, argv);
    owns_mpi_ = true;
  }
  MPI_Comm_rank(MPI_COMM_WORLD, &rank_);
  MPI_Comm_size(MPI_COMM_WORLD, &size_);
}

ParallelContext::~ParallelContext() {
  int finalized = 0;
  MPI_Finalized(&finalized);
  if (owns_mpi_ && finalized == 0) {
    MPI_Finalize();
  }
}

void ParallelContext::Barrier() const { MPI_Barrier(MPI_COMM_WORLD); }

Real ParallelContext::Min(const Real value) const {
  Real global = value;
  MPI_Allreduce(&value, &global, 1, MPI_DOUBLE, MPI_MIN, MPI_COMM_WORLD);
  return global;
}

Real ParallelContext::Max(const Real value) const {
  Real global = value;
  MPI_Allreduce(&value, &global, 1, MPI_DOUBLE, MPI_MAX, MPI_COMM_WORLD);
  return global;
}

double ParallelContext::WallTime() const { return MPI_Wtime(); }
