#ifndef DECS_HPP
#define DECS_HPP

#include <algorithm>
#include <type_traits>

// Define real types
#ifndef ConsReal
#define ConsReal double
#endif
using Real = ConsReal;

#ifndef FluxReal
#define FluxReal Real
#endif
using FReal = FluxReal;

#if Real == FluxReal
#define Real2Flux(x) (x)
#define Flux2Real(x) (x)
#else
#define Real2Flux(x) static_cast<FReal>(x)
#define Flux2Real(x) static_cast<Real>(x)
#endif

// Define debug flag
#define DEBUG 1

// for OpenMP 4.0 SIMD vectorization, control width of SIMD lanes
#if defined(__AVX512F__)
#define SIMD_WIDTH 8
#elif defined(__AVX__)
#define SIMD_WIDTH 4
#elif defined(__SSE2__)
#define SIMD_WIDTH 2
#else
#define SIMD_WIDTH 4
#endif

#define CACHELINE_BYTES 64

// MPI related
#ifndef MPI_NUM_RANKS
#define MPI_NUM_RANKS 1
#endif
#ifndef MPI_ENABLED
#define MPI_ENABLED 0
#endif

// Helper functions
template <typename T>
constexpr T ceil_constexpr(double x) {
  static_assert(std::is_integral<T>::value, "ceil_constexpr requires an integral T");
  if (static_cast<T>(x) == x) {
    return static_cast<T>(x);
  } else {
    return static_cast<T>(x + 1);
  }
}

// Setup namespaces
namespace eos {
#ifndef GAMMA
#define GAMMA 5. / 3.
#endif
  constexpr Real gamma = GAMMA;
  constexpr Real gm1 = gamma - 1.;
  constexpr Real inv_gamma = 1. / gamma;
  constexpr Real inv_gm1 = 1. / gm1;

  static_assert(gamma > 1.0, "GAMMA must be greater than 1");
}  // namespace eos

namespace sim {
  constexpr unsigned int ndim = 2;
  constexpr unsigned int nvar = 4;
  constexpr unsigned int nghost = 2;
#ifndef SIM_NX1
#define SIM_NX1 128
#endif
  constexpr unsigned int nx1 = SIM_NX1;
#ifndef SIM_NX2
#define SIM_NX2 128
#endif
  constexpr unsigned int nx2 = SIM_NX2;
  constexpr Real nx1_nx2 = nx1 / static_cast<Real>(nx2);
  constexpr Real nx2_nx1 = nx2 / static_cast<Real>(nx1);
  constexpr unsigned int ncells = nx1 * nx2;
#ifndef SIM_X1MAX
  constexpr Real x1max = std::max(nx1_nx2, nx2_nx1) * 0.5;
#else
  constexpr Real xmax = SIM_XMAX;
#endif
#ifndef SIM_X1MIN
  constexpr Real x1min = -x1max;
#else
  constexpr Real xmin = SIM_XMIN;
#endif
#ifndef SIM_X2MAX
  constexpr Real x2max = nx2_nx1 * x1max;
#else
  constexpr Real xmax = SIM_XMAX;
#endif
#ifndef SIM_X2MIN
  constexpr Real x2min = nx2_nx1 * x1min;
#else
  constexpr Real xmin = SIM_XMIN;
#endif
  constexpr Real dx1 = (x1max - x1min) / nx1;
  constexpr Real dx2 = (x2max - x2min) / nx2;
  constexpr Real dx1i = 1. / dx1;
  constexpr Real dx2i = 1. / dx2;
#ifndef BLOCK_NX1
#define BLOCK_NX1 SIM_NX1
#endif
#ifndef BLOCK_NX2
#define BLOCK_NX2 SIM_NX2
#endif
  constexpr unsigned int nblocks1 = nx1 / BLOCK_NX1;
  constexpr unsigned int nblocks2 = nx2 / BLOCK_NX2;
  constexpr unsigned int nblocks = nblocks1 * nblocks2;
  constexpr unsigned int nlocal =
      ceil_constexpr<unsigned int>(nblocks / static_cast<double>(MPI_NUM_RANKS));
}  // namespace sim

namespace block {
  constexpr unsigned int nvar = sim::nvar;
  constexpr unsigned int nghost = sim::nghost;
  constexpr unsigned int nx1 = BLOCK_NX1;
  constexpr unsigned int nx2 = BLOCK_NX2;
}  // namespace block

static_assert(sim::nx1 % block::nx1 == 0, "SIM_NX1 must be divisible by BLOCK_NX1");
static_assert(sim::nx2 % block::nx2 == 0, "SIM_NX2 must be divisible by BLOCK_NX2");

// Forward declarations of classes
class Mesh;
class MeshBlock;

#endif  // DECS_HPP
