/**
 * @file decs.hpp
 * @brief Compile-time declarations, global configuration defaults, and shared utility
 * types.
 */

#ifndef DECS_HPP
#define DECS_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

/** @def ConsReal
 * @brief Override the scalar type used for conserved-state storage before including this
 * header.
 */
#ifndef ConsReal
#define ConsReal double
#endif
/** @brief Scalar type used for conserved and primitive hydrodynamic quantities. */
using Real = ConsReal;

/** @def FluxReal
 * @brief Override the scalar type used for flux calculations before including this
 * header.
 */
#ifndef FluxReal
#define FluxReal Real
#endif
/** @brief Scalar type reserved for flux calculations and storage. */
using FReal = FluxReal;

/**
 * @brief Equation-of-state constants for an ideal gas.
 */
namespace eos {
/** @def GAMMA
 * @brief Override the ideal-gas ratio of specific heats before including this header.
 */
#ifndef GAMMA
#define GAMMA (5.0 / 3.0)
#endif
  /** @brief Ratio of specific heats. */
  constexpr Real gamma = static_cast<Real>(GAMMA);
  /** @brief `gamma - 1`, used in pressure-energy conversions. */
  constexpr Real gm1 = gamma - static_cast<Real>(1.0);
  /** @brief Multiplicative inverse of `gamma`. */
  constexpr Real inv_gamma = static_cast<Real>(1.0) / gamma;
  /** @brief Multiplicative inverse of `gamma - 1`. */
  constexpr Real inv_gm1 = static_cast<Real>(1.0) / gm1;
  static_assert(gamma > static_cast<Real>(1.0), "GAMMA must be greater than one");
}  // namespace eos

/**
 * @brief Global simulation constants and compile-time defaults.
 */
namespace sim {
/** @def STREAM_DIM
 * @brief Set the number of active spatial dimensions compiled into the solver.
 */
#ifndef STREAM_DIM
#define STREAM_DIM 2
#endif
  /** @brief Number of active spatial dimensions compiled into the solver. */
  constexpr int ndim = STREAM_DIM;
  static_assert(ndim >= 1 && ndim <= 3, "STREAM_DIM must be 1, 2, or 3");

  /** @brief Number of ghost zones stored on each side of an active extent. */
  constexpr int nghost = 2;
  /** @brief Number of primitive or conserved variables. */
  constexpr int nvar = ndim + 2;
  /** @brief Spatial reconstruction order used by face reconstruction. */
  constexpr int reconstruction_order = 2;
  /** @brief Lower bound applied to primitive pressure values. */
  constexpr Real pressure_floor = static_cast<Real>(1.0e-12);
  /** @brief Lower bound applied to mass density values. */
  constexpr Real density_floor = static_cast<Real>(1.0e-12);

/** @def SIM_NX1
 * @brief Set the default global active cell count along `x1`.
 */
#ifndef SIM_NX1
#define SIM_NX1 128
#endif
/** @def SIM_NX2
 * @brief Set the default global active cell count along `x2`.
 */
#ifndef SIM_NX2
#define SIM_NX2 128
#endif
/** @def SIM_NX3
 * @brief Set the default global active cell count along `x3`.
 */
#ifndef SIM_NX3
#define SIM_NX3 32
#endif

  /** @brief Default global cell count along `x1`. */
  constexpr int default_nx1 = SIM_NX1;
  /** @brief Default global cell count along `x2`, or one in lower-dimensional runs. */
  constexpr int default_nx2 = (ndim >= 2) ? SIM_NX2 : 1;
  /** @brief Default global cell count along `x3`, or one in lower-dimensional runs. */
  constexpr int default_nx3 = (ndim >= 3) ? SIM_NX3 : 1;
}  // namespace sim

/** @brief Compile-time axis selected by axis-aware problem generators. */
namespace problem_config {
/** @def PROBLEM_AXIS
 * @brief Select the axis used by an axis-aware problem generator.
 */
#ifndef PROBLEM_AXIS
#define PROBLEM_AXIS 0
#endif
  /** @brief Compile-time axis selected by axis-aware problem generators. */
  constexpr int axis = PROBLEM_AXIS;
}  // namespace problem_config

/**
 * @brief Compile-time block dimensions and ghost-zone-expanded extents.
 */
namespace block {
/** @def BLOCK_NX1
 * @brief Set the active block extent along `x1`.
 */
#ifndef BLOCK_NX1
#define BLOCK_NX1 64
#endif
/** @def BLOCK_NX2
 * @brief Set the active block extent along `x2`.
 */
#ifndef BLOCK_NX2
#define BLOCK_NX2 64
#endif
/** @def BLOCK_NX3
 * @brief Set the active block extent along `x3`.
 */
#ifndef BLOCK_NX3
#define BLOCK_NX3 32
#endif
  /** @brief Active cells per block along `x1`. */
  constexpr int nx1 = BLOCK_NX1;
  /** @brief Active cells per block along `x2`, or one in lower-dimensional runs. */
  constexpr int nx2 = (sim::ndim >= 2) ? BLOCK_NX2 : 1;
  /** @brief Active cells per block along `x3`, or one in lower-dimensional runs. */
  constexpr int nx3 = (sim::ndim >= 3) ? BLOCK_NX3 : 1;
  /** @brief Total stored cells per block along `x1`, including ghost zones. */
  constexpr int total_nx1 = nx1 + (2 * sim::nghost);
  /** @brief Total stored cells per block along `x2`, including ghost zones. */
  constexpr int total_nx2 = (sim::ndim >= 2) ? (nx2 + (2 * sim::nghost)) : 1;
  /** @brief Total stored cells per block along `x3`, including ghost zones. */
  constexpr int total_nx3 = (sim::ndim >= 3) ? (nx3 + (2 * sim::nghost)) : 1;
}  // namespace block

/**
 * @brief Supported block-ordering schemes used to assign global block identifiers.
 */
enum class BlockIndexScheme : std::uint8_t {
  /** @brief Lexicographic flattening with `x1` fastest, then `x2`, then `x3`. */
  row_major = 0,
  /** @brief Morton bit-interleaving, also known as Z-order. */
  morton = 1,
  /** @brief Hilbert traversal over a virtually padded power-of-two lattice. */
  hilbert = 2
};

/** @def BLOCK_INDEX_SCHEME
 * @brief Set the compile-time block indexing scheme before including this header.
 */
#ifndef BLOCK_INDEX_SCHEME
#define BLOCK_INDEX_SCHEME 0
#endif

static_assert(BLOCK_INDEX_SCHEME >= 0 && BLOCK_INDEX_SCHEME <= 2,
              "BLOCK_INDEX_SCHEME must be 0 (row_major), 1 (morton/z_order), or 2 "
              "(hilbert)");

/**
 * @brief Block-indexing configuration helpers.
 */
namespace block_index {
  /** @brief Selected compile-time block-indexing scheme. */
  constexpr BlockIndexScheme scheme = static_cast<BlockIndexScheme>(BLOCK_INDEX_SCHEME);

  /**
   * @brief Return the human-readable name of one block-indexing scheme.
   * @param value Enumerated scheme value.
   * @return Stable lowercase configuration name.
   */
  constexpr const char* Name(const BlockIndexScheme value) {
    switch (value) {
      case BlockIndexScheme::row_major:
        return "row_major";
      case BlockIndexScheme::morton:
        return "morton";
      case BlockIndexScheme::hilbert:
        return "hilbert";
    }
    return "unknown";
  }
}  // namespace block_index

/**
 * @brief Variable-index helpers for primitive and conserved states.
 */
namespace hydro_index {
  /** @brief Density index. */
  constexpr int idn = 0;
  /** @brief Velocity or momentum component index along `x1`. */
  constexpr int iv1 = 1;
  /** @brief Velocity or momentum component index along `x2`. */
  constexpr int iv2 = 2;
  /** @brief Velocity or momentum component index along `x3`. */
  constexpr int iv3 = 3;
  /** @brief Total energy or pressure index. */
  constexpr int ien = sim::ndim + 1;

  /**
   * @brief Return the momentum-component index for one direction.
   * @param dir Direction index.
   * @return Offset in the state vector.
   */
  constexpr int MomentumIndex(const int dir) { return dir + 1; }

  /**
   * @brief Return the velocity-component index for one direction.
   * @param dir Direction index.
   * @return Offset in the primitive state vector.
   */
  constexpr int VelocityIndex(const int dir) { return dir + 1; }
}  // namespace hydro_index

/**
 * @brief Supported physical boundary conditions.
 */
enum class BoundaryType : std::uint8_t {
  /** @brief Periodic wraparound across the domain boundary. */
  periodic = 0,
  /** @brief Zero-gradient outflow extrapolation. */
  outflow = 1,
  /** @brief Reflecting wall with normal momentum sign reversal. */
  reflecting = 2
};

/** @def DOMAIN_X1_MIN
 * @brief Set the default lower domain bound along `x1`.
 */
#ifndef DOMAIN_X1_MIN
#define DOMAIN_X1_MIN 0.0
#endif
/** @def DOMAIN_X1_MAX
 * @brief Set the default upper domain bound along `x1`.
 */
#ifndef DOMAIN_X1_MAX
#define DOMAIN_X1_MAX 1.0
#endif
/** @def DOMAIN_X2_MIN
 * @brief Set the default lower domain bound along `x2`.
 */
#ifndef DOMAIN_X2_MIN
#define DOMAIN_X2_MIN 0.0
#endif
/** @def DOMAIN_X2_MAX
 * @brief Set the default upper domain bound along `x2`.
 */
#ifndef DOMAIN_X2_MAX
#define DOMAIN_X2_MAX 1.0
#endif
/** @def DOMAIN_X3_MIN
 * @brief Set the default lower domain bound along `x3`.
 */
#ifndef DOMAIN_X3_MIN
#define DOMAIN_X3_MIN 0.0
#endif
/** @def DOMAIN_X3_MAX
 * @brief Set the default upper domain bound along `x3`.
 */
#ifndef DOMAIN_X3_MAX
#define DOMAIN_X3_MAX 1.0
#endif
/** @def SIM_TEND
 * @brief Set the default final simulation time.
 */
#ifndef SIM_TEND
#define SIM_TEND 0.05
#endif

/** @def BOUNDARY_X1_LOWER
 * @brief Set the integer boundary code on the lower `x1` face.
 */
#ifndef BOUNDARY_X1_LOWER
#define BOUNDARY_X1_LOWER 1
#endif
/** @def BOUNDARY_X1_UPPER
 * @brief Set the integer boundary code on the upper `x1` face.
 */
#ifndef BOUNDARY_X1_UPPER
#define BOUNDARY_X1_UPPER 1
#endif
/** @def BOUNDARY_X2_LOWER
 * @brief Set the integer boundary code on the lower `x2` face.
 */
#ifndef BOUNDARY_X2_LOWER
#define BOUNDARY_X2_LOWER 1
#endif
/** @def BOUNDARY_X2_UPPER
 * @brief Set the integer boundary code on the upper `x2` face.
 */
#ifndef BOUNDARY_X2_UPPER
#define BOUNDARY_X2_UPPER 1
#endif
/** @def BOUNDARY_X3_LOWER
 * @brief Set the integer boundary code on the lower `x3` face.
 */
#ifndef BOUNDARY_X3_LOWER
#define BOUNDARY_X3_LOWER 1
#endif
/** @def BOUNDARY_X3_UPPER
 * @brief Set the integer boundary code on the upper `x3` face.
 */
#ifndef BOUNDARY_X3_UPPER
#define BOUNDARY_X3_UPPER 1
#endif

/**
 * @brief Check whether an integer boundary code maps to a supported boundary type.
 * @param code Integer boundary code.
 * @return `true` for codes in `[0, 2]`.
 */
constexpr bool ValidBoundaryCode(const int code) { return code >= 0 && code <= 2; }

/**
 * @brief Convert an integer boundary code to an enum value.
 * @param code Integer boundary code.
 * @return Corresponding boundary enum.
 */
constexpr BoundaryType BoundaryFromCode(const int code) {
  if (code == 0) {
    return BoundaryType::periodic;
  }
  if (code == 1) {
    return BoundaryType::outflow;
  }
  return BoundaryType::reflecting;
}

static_assert(ValidBoundaryCode(BOUNDARY_X1_LOWER),
              "BOUNDARY_X1_LOWER must be 0, 1, or 2");
static_assert(ValidBoundaryCode(BOUNDARY_X1_UPPER),
              "BOUNDARY_X1_UPPER must be 0, 1, or 2");
static_assert(ValidBoundaryCode(BOUNDARY_X2_LOWER),
              "BOUNDARY_X2_LOWER must be 0, 1, or 2");
static_assert(ValidBoundaryCode(BOUNDARY_X2_UPPER),
              "BOUNDARY_X2_UPPER must be 0, 1, or 2");
static_assert(ValidBoundaryCode(BOUNDARY_X3_LOWER),
              "BOUNDARY_X3_LOWER must be 0, 1, or 2");
static_assert(ValidBoundaryCode(BOUNDARY_X3_UPPER),
              "BOUNDARY_X3_UPPER must be 0, 1, or 2");

/**
 * @brief Default domain extents and end time compiled into the binary.
 */
namespace domain {
  /** @brief Default lower coordinate bound along `x1`. */
  constexpr Real x1min = static_cast<Real>(DOMAIN_X1_MIN);
  /** @brief Default upper coordinate bound along `x1`. */
  constexpr Real x1max = static_cast<Real>(DOMAIN_X1_MAX);
  /** @brief Default lower coordinate bound along `x2`. */
  constexpr Real x2min = static_cast<Real>(DOMAIN_X2_MIN);
  /** @brief Default upper coordinate bound along `x2`. */
  constexpr Real x2max = static_cast<Real>(DOMAIN_X2_MAX);
  /** @brief Default lower coordinate bound along `x3`. */
  constexpr Real x3min = static_cast<Real>(DOMAIN_X3_MIN);
  /** @brief Default upper coordinate bound along `x3`. */
  constexpr Real x3max = static_cast<Real>(DOMAIN_X3_MAX);
  /** @brief Default final simulation time. */
  constexpr Real tend = static_cast<Real>(SIM_TEND);
}  // namespace domain

/**
 * @brief Lower and upper boundary conditions for each coordinate direction.
 */
struct BoundaryConfig {
  /** @brief Boundary condition on the lower face of each axis. */
  std::array<BoundaryType, 3> lower{BoundaryFromCode(BOUNDARY_X1_LOWER),
                                    BoundaryFromCode(BOUNDARY_X2_LOWER),
                                    BoundaryFromCode(BOUNDARY_X3_LOWER)};
  /** @brief Boundary condition on the upper face of each axis. */
  std::array<BoundaryType, 3> upper{BoundaryFromCode(BOUNDARY_X1_UPPER),
                                    BoundaryFromCode(BOUNDARY_X2_UPPER),
                                    BoundaryFromCode(BOUNDARY_X3_UPPER)};
};

/**
 * @brief Runtime configuration for one simulation.
 */
struct SimulationConfig {
  /** @brief Global active cell count along `x1`. */
  int nx1 = sim::default_nx1;
  /** @brief Global active cell count along `x2`. */
  int nx2 = sim::default_nx2;
  /** @brief Global active cell count along `x3`. */
  int nx3 = sim::default_nx3;
  /** @brief Domain lower bound along `x1`. */
  Real x1min = domain::x1min;
  /** @brief Domain upper bound along `x1`. */
  Real x1max = domain::x1max;
  /** @brief Domain lower bound along `x2`. */
  Real x2min = domain::x2min;
  /** @brief Domain upper bound along `x2`. */
  Real x2max = domain::x2max;
  /** @brief Domain lower bound along `x3`. */
  Real x3min = domain::x3min;
  /** @brief Domain upper bound along `x3`. */
  Real x3max = domain::x3max;
  /** @brief CFL safety factor applied to the estimated timestep. */
  Real cfl = static_cast<Real>(0.4);
  /** @brief Final simulation time. */
  Real final_time = domain::tend;
  /** @brief Optional hard stop on the number of timesteps; negative disables the limit.
   */
  int max_steps = -1;
  /** @brief Output cadence in timesteps; zero disables periodic output. */
  int output_interval = 16;
  /** @brief Output filename prefix. */
  std::string output_prefix = "streamline";
  /** @brief Boundary conditions for each side of each coordinate axis. */
  BoundaryConfig boundaries{};
};

class Mesh;
class MeshBlock;

/**
 * @brief Return the first active-zone index for a dimension.
 * @param dim Direction index.
 * @return `sim::nghost` for active dimensions and zero for collapsed dimensions.
 */
[[nodiscard]] constexpr int ActiveBegin(const int dim) {
  return (dim < sim::ndim) ? sim::nghost : 0;
}

/**
 * @brief Return the active-zone extent for a dimension.
 * @param dim Direction index.
 * @return Block extent without ghost zones.
 */
[[nodiscard]] constexpr int ActiveExtent(const int dim) {
  if (dim == 0) {
    return block::nx1;
  }
  if (dim == 1) {
    return block::nx2;
  }
  return block::nx3;
}

/**
 * @brief Return the stored extent for a dimension including ghost zones.
 * @param dim Direction index.
 * @return Block extent with ghost zones.
 */
[[nodiscard]] constexpr int TotalExtent(const int dim) {
  if (dim == 0) {
    return block::total_nx1;
  }
  if (dim == 1) {
    return block::total_nx2;
  }
  return block::total_nx3;
}

/**
 * @brief Convert a boundary enum to a human-readable string.
 * @param boundary Boundary enum value.
 * @return Lowercase boundary-condition name.
 */
[[nodiscard]] inline std::string ToString(const BoundaryType boundary) {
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

/**
 * @brief Convert an integer index to the array index type used by STL containers.
 * @param value Signed integer index.
 * @return Unsigned index value suitable for `std::array` access.
 */
[[nodiscard]] constexpr std::size_t ArrayIndex(const int value) {
  return static_cast<std::size_t>(value);
}

#endif  // DECS_HPP
