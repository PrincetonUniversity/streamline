/**
 * @file parallel.cpp
 * @brief MPI runtime wrapper implementation.
 */

#include "parallel.hpp"

// NOLINTBEGIN(misc-include-cleaner,bugprone-casting-through-void)

/** @brief Initialize MPI on demand and cache rank metadata. */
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

/** @brief Finalize MPI only when this context owns the initialization. */
ParallelContext::~ParallelContext() {
  int finalized = 0;
  MPI_Finalized(&finalized);
  if (owns_mpi_ && finalized == 0) {
    MPI_Finalize();
  }
}

/** @brief Synchronize all ranks in `MPI_COMM_WORLD`. */
void ParallelContext::Barrier() { MPI_Barrier(MPI_COMM_WORLD); }

/** @brief Reduce one scalar value to the global minimum. */
Real ParallelContext::Min(const Real value) {
  Real global = value;
  MPI_Allreduce(&value, &global, 1, MPI_DOUBLE, MPI_MIN, MPI_COMM_WORLD);
  return global;
}

/** @brief Reduce one scalar value to the global maximum. */
Real ParallelContext::Max(const Real value) {
  Real global = value;
  MPI_Allreduce(&value, &global, 1, MPI_DOUBLE, MPI_MAX, MPI_COMM_WORLD);
  return global;
}

/** @brief Query the MPI wall-clock timer. */
double ParallelContext::WallTime() { return MPI_Wtime(); }

// NOLINTEND(misc-include-cleaner,bugprone-casting-through-void)
