/**
 * @file boundary.hpp
 * @brief Ghost-zone exchange and physical boundary fill interfaces.
 */

#ifndef BOUNDARY_HPP
#define BOUNDARY_HPP

#include <cstdint>

#include "decs.hpp"

class Mesh;
class MeshBlock;

/**
 * @brief Enumerates the six logical faces of a mesh block.
 */
enum class Face : std::uint8_t {
  /** @brief Lower face normal to `x1`. */
  x1_lower = 0,
  /** @brief Upper face normal to `x1`. */
  x1_upper = 1,
  /** @brief Lower face normal to `x2`. */
  x2_lower = 2,
  /** @brief Upper face normal to `x2`. */
  x2_upper = 3,
  /** @brief Lower face normal to `x3`. */
  x3_lower = 4,
  /** @brief Upper face normal to `x3`. */
  x3_upper = 5
};

/**
 * @brief Map a face identifier to its coordinate direction.
 * @param face Logical block face.
 * @return Direction index in `[0, sim::ndim)`.
 */
[[nodiscard]] int FaceDimension(Face face);

/**
 * @brief Report whether a face lies on the upper side of its coordinate axis.
 * @param face Logical block face.
 * @return `true` for upper faces and `false` for lower faces.
 */
[[nodiscard]] bool FaceIsUpper(Face face);

/**
 * @brief Return the opposing face on the same coordinate axis.
 * @param face Logical block face.
 * @return Face with the opposite orientation.
 */
[[nodiscard]] Face OppositeFace(Face face);

/**
 * @brief Boundary-condition helpers for block ghost zones.
 */
namespace boundary {

  void FillPhysicalBoundary(MeshBlock* block, Face face, BoundaryType type);

  void CopyLocalNeighbor(MeshBlock* destination, Face face, const MeshBlock& source);

  void ExchangeGhostZones(Mesh* mesh);

}  // namespace boundary

#endif  // BOUNDARY_HPP
