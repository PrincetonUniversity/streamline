#ifndef BOUNDARY_HPP
#define BOUNDARY_HPP

#include <vector>

#include "decs.hpp"

enum class Face : int { x1_lower = 0, x1_upper = 1, x2_lower = 2, x2_upper = 3, x3_lower = 4, x3_upper = 5 };

int FaceDimension(Face face);
bool FaceIsUpper(Face face);
Face OppositeFace(Face face);

namespace boundary {

void FillPhysicalBoundary(MeshBlock* block, Face face, BoundaryType type);
void CopyLocalNeighbor(MeshBlock* destination, Face face, const MeshBlock& source);
void ExchangeGhostZones(Mesh* mesh);

}  // namespace boundary

#endif  // BOUNDARY_HPP
