/**
 * @file parallel.hpp
 * @brief MPI lifecycle and collective utility wrapper.
 */

#ifndef PARALLEL_HPP
#define PARALLEL_HPP

#include <mpi.h>

#include "decs.hpp"

/**
 * @brief Lightweight owner of the MPI runtime used by the solver.
 *
 * The context initializes MPI only if it was not already initialized by the caller.
 */
class ParallelContext {
 public:
  /**
   * @brief Construct the MPI context and discover rank information.
   * @param argc Command-line argument count passed through to `MPI_Init` when needed.
   * @param argv Command-line argument vector passed through to `MPI_Init` when needed.
   */
  ParallelContext(int* argc, char*** argv);

  /** @brief Finalize MPI if this object initialized it. */
  ~ParallelContext();

  /**
   * @brief Return the calling rank in `MPI_COMM_WORLD`.
   * @return Cached rank value for the calling process.
   */
  [[nodiscard]] int rank() const { return rank_; }

  /**
   * @brief Return the size of `MPI_COMM_WORLD`.
   * @return Cached communicator size.
   */
  [[nodiscard]] int size() const { return size_; }

  /**
   * @brief Report whether this rank is the designated root rank.
   * @return `true` when `rank() == 0`.
   */
  [[nodiscard]] bool is_root() const { return rank_ == 0; }

  /**
   * @brief Return the communicator used throughout the code.
   * @return `MPI_COMM_WORLD` or the Open MPI equivalent handle.
   */
  [[nodiscard]] static MPI_Comm comm() {
#ifdef OPEN_MPI
    return reinterpret_cast<MPI_Comm>(&ompi_mpi_comm_world);
#else
    return MPI_COMM_WORLD;
#endif
  }

  /** @brief Synchronize all ranks in `MPI_COMM_WORLD`. */
  static void Barrier();

  /**
   * @brief Compute the global minimum of one scalar value.
   * @param value Local value on the calling rank.
   * @return Minimum over all ranks.
   */
  [[nodiscard]] static Real Min(Real value);

  /**
   * @brief Compute the global maximum of one scalar value.
   * @param value Local value on the calling rank.
   * @return Maximum over all ranks.
   */
  [[nodiscard]] static Real Max(Real value);

  /**
   * @brief Return the current MPI wall-clock time.
   * @return Time in seconds from the MPI implementation timer.
   */
  [[nodiscard]] static double WallTime();

 private:
  /** @brief Whether this instance is responsible for calling `MPI_Finalize`. */
  bool owns_mpi_ = false;
  /** @brief Cached rank in `MPI_COMM_WORLD`. */
  int rank_ = 0;
  /** @brief Cached communicator size for `MPI_COMM_WORLD`. */
  int size_ = 1;
};

#endif  // PARALLEL_HPP
