#ifndef STREAM_MACROS_HPP
#define STREAM_MACROS_HPP

#define STREAM_PRAGMA_IMPL(x) _Pragma(#x)
#define STREAM_PRAGMA(x) STREAM_PRAGMA_IMPL(x)

#ifndef STREAM_GPU
#define STREAM_GPU 0
#endif

#if STREAM_GPU
#define STREAM_GPU_ENABLED 1
#else
#define STREAM_GPU_ENABLED 0
#endif

#if defined(__clang__) || defined(__GNUC__)
#define STREAM_FORCEINLINE inline __attribute__((always_inline))
#else
#define STREAM_FORCEINLINE inline
#endif

#define STREAM_HOST_DEVICE

#if defined(_OPENMP)
#define STREAM_SIMD_PRAGMA STREAM_PRAGMA(omp simd)
#if STREAM_GPU_ENABLED
#define STREAM_GPU_PARALLEL_FOR STREAM_PRAGMA(omp target teams distribute parallel for simd)
#else
#define STREAM_GPU_PARALLEL_FOR
#endif
#else
#define STREAM_SIMD_PRAGMA
#define STREAM_GPU_PARALLEL_FOR
#endif

#endif  // STREAM_MACROS_HPP
