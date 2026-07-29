/**
 * @file self_tests.hpp
 * @brief Lightweight correctness checks for the solver.
 */

#ifndef SELF_TESTS_HPP
#define SELF_TESTS_HPP

class ParallelContext;

/**
 * @brief Execute the lightweight correctness test suite.
 * @param parallel MPI context used to coordinate diagnostics and collective operations.
 * @return `true` when all self-tests pass.
 */
[[nodiscard]] bool RunSelfTests(const ParallelContext& parallel);

#endif  // SELF_TESTS_HPP
