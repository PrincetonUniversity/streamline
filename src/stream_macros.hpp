/**
 * @file stream_macros.hpp
 * @brief Preprocessor helpers for pragmas, inlining, and optional accelerator builds.
 */

#ifndef STREAM_MACROS_HPP
#define STREAM_MACROS_HPP

/** @brief Convert a token sequence into a pragma payload. */
#define STREAM_PRAGMA_IMPL(x) _Pragma(#x)
/** @brief Emit a pragma from a macro argument. */
#define STREAM_PRAGMA(x) STREAM_PRAGMA_IMPL(x)

/** @def STREAM_GPU
 * @brief Enable accelerator-specific code paths when set to a nonzero value.
 */
#ifndef STREAM_GPU
#define STREAM_GPU 0
#endif

#if STREAM_GPU
/** @brief Indicates that accelerator-specific code paths are enabled. */
#define STREAM_GPU_ENABLED 1
#else
/** @brief Indicates that accelerator-specific code paths are disabled. */
#define STREAM_GPU_ENABLED 0
#endif

#if defined(__clang__) || defined(__GNUC__)
/** @brief Request aggressive inlining for hot helper functions. */
#define STREAM_FORCEINLINE inline __attribute__((always_inline))
#else
/** @brief Fallback inline annotation when compiler-specific attributes are unavailable.
 */
#define STREAM_FORCEINLINE inline
#endif

/** @brief Placeholder host/device annotation for future accelerator portability work. */
#define STREAM_HOST_DEVICE

#ifdef _OPENMP
/** @brief SIMD loop annotation used on supported compilers. */
#define STREAM_SIMD_PRAGMA STREAM_PRAGMA(omp simd)
#if STREAM_GPU_ENABLED
/** @brief OpenMP target teams pragma used for GPU-offloaded loops. */
#define STREAM_GPU_PARALLEL_FOR STREAM_PRAGMA(omp target teams distribute parallel for simd)
#else
/** @brief Empty fallback when OpenMP is enabled without GPU offload. */
#define STREAM_GPU_PARALLEL_FOR
#endif
#else
/** @brief Empty fallback when OpenMP SIMD support is unavailable. */
#define STREAM_SIMD_PRAGMA
/** @brief Empty fallback when OpenMP target offload support is unavailable. */
#define STREAM_GPU_PARALLEL_FOR
#endif

#endif  // STREAM_MACROS_HPP
