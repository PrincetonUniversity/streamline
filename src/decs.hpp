#ifndef DECS_HPP
#define DECS_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "stream_macros.hpp"

#ifndef ConsReal
#define ConsReal double
#endif
using Real = ConsReal;

#ifndef FluxReal
#define FluxReal Real
#endif
using FReal = FluxReal;

namespace eos {
#ifndef GAMMA
#define GAMMA (5.0 / 3.0)
#endif
constexpr Real gamma = static_cast<Real>(GAMMA);
constexpr Real gm1 = gamma - static_cast<Real>(1.0);
constexpr Real inv_gamma = static_cast<Real>(1.0) / gamma;
constexpr Real inv_gm1 = static_cast<Real>(1.0) / gm1;
static_assert(gamma > static_cast<Real>(1.0), "GAMMA must be greater than one");
}  // namespace eos

namespace sim {
#ifndef STREAM_DIM
#define STREAM_DIM 2
#endif
constexpr int ndim = STREAM_DIM;
static_assert(ndim >= 1 && ndim <= 3, "STREAM_DIM must be 1, 2, or 3");

constexpr int nghost = 2;
constexpr int nvar = ndim + 2;
constexpr int reconstruction_order = 2;
constexpr Real pressure_floor = static_cast<Real>(1.0e-12);
constexpr Real density_floor = static_cast<Real>(1.0e-12);

#ifndef SIM_NX1
#define SIM_NX1 128
#endif
#ifndef SIM_NX2
#define SIM_NX2 128
#endif
#ifndef SIM_NX3
#define SIM_NX3 32
#endif

constexpr int default_nx1 = SIM_NX1;
constexpr int default_nx2 = (ndim >= 2) ? SIM_NX2 : 1;
constexpr int default_nx3 = (ndim >= 3) ? SIM_NX3 : 1;
}  // namespace sim

namespace block {
#ifndef BLOCK_NX1
#define BLOCK_NX1 64
#endif
#ifndef BLOCK_NX2
#define BLOCK_NX2 64
#endif
#ifndef BLOCK_NX3
#define BLOCK_NX3 32
#endif
constexpr int nx1 = BLOCK_NX1;
constexpr int nx2 = (sim::ndim >= 2) ? BLOCK_NX2 : 1;
constexpr int nx3 = (sim::ndim >= 3) ? BLOCK_NX3 : 1;
constexpr int total_nx1 = nx1 + 2 * sim::nghost;
constexpr int total_nx2 = (sim::ndim >= 2) ? nx2 + 2 * sim::nghost : 1;
constexpr int total_nx3 = (sim::ndim >= 3) ? nx3 + 2 * sim::nghost : 1;
}  // namespace block

namespace hydro_index {
constexpr int idn = 0;
constexpr int iv1 = 1;
constexpr int iv2 = 2;
constexpr int iv3 = 3;
constexpr int ien = sim::ndim + 1;

constexpr int MomentumIndex(const int dir) { return dir + 1; }
constexpr int VelocityIndex(const int dir) { return dir + 1; }
}  // namespace hydro_index

enum class BoundaryType : std::uint8_t { periodic = 0, outflow = 1, reflecting = 2 };
enum class ProblemKind : std::uint8_t {
  sod = 0,
  kelvin_helmholtz = 1,
  blast = 2,
  uniform = 3
};

struct BoundaryConfig {
  std::array<BoundaryType, 3> lower{
      BoundaryType::outflow, BoundaryType::outflow, BoundaryType::outflow};
  std::array<BoundaryType, 3> upper{
      BoundaryType::outflow, BoundaryType::outflow, BoundaryType::outflow};
};

struct SimulationConfig {
  int nx1 = sim::default_nx1;
  int nx2 = sim::default_nx2;
  int nx3 = sim::default_nx3;
  Real x1min = static_cast<Real>(0.0);
  Real x1max = static_cast<Real>(1.0);
  Real x2min = static_cast<Real>(0.0);
  Real x2max = static_cast<Real>(1.0);
  Real x3min = static_cast<Real>(0.0);
  Real x3max = static_cast<Real>(1.0);
  Real cfl = static_cast<Real>(0.4);
  Real final_time = static_cast<Real>(0.05);
  int max_steps = -1;
  int output_interval = 16;
  ProblemKind problem = ProblemKind::sod;
  std::string output_prefix = "streamline";
  BoundaryConfig boundaries{};
};

class Mesh;
class MeshBlock;

constexpr int ActiveBegin(const int dim) { return (dim < sim::ndim) ? sim::nghost : 0; }

constexpr int ActiveExtent(const int dim) {
  return (dim == 0) ? block::nx1 : ((dim == 1) ? block::nx2 : block::nx3);
}

constexpr int TotalExtent(const int dim) {
  return (dim == 0) ? block::total_nx1 : ((dim == 1) ? block::total_nx2 : block::total_nx3);
}

inline std::string ToString(const BoundaryType boundary) {
  switch (boundary) {
    case BoundaryType::periodic:
      return "periodic";
    case BoundaryType::outflow:
      return "outflow";
    case BoundaryType::reflecting:
      return "reflecting";
  }
  return "unknown";
}

inline std::string ToString(const ProblemKind problem) {
  switch (problem) {
    case ProblemKind::sod:
      return "sod";
    case ProblemKind::kelvin_helmholtz:
      return "kelvin_helmholtz";
    case ProblemKind::blast:
      return "blast";
    case ProblemKind::uniform:
      return "uniform";
  }
  return "unknown";
}

constexpr std::size_t ArrayIndex(const int value) {
  return static_cast<std::size_t>(value);
}

#endif  // DECS_HPP
