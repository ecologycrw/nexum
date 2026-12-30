#pragma once

// Where a line of sight meets the ground of a map, such as the one that goes from the camera through the
// mouse. How far it goes is of the game, which gives its end (INV-03).

#include <optional>

#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"

namespace nexum::gridrpg {

// A straight line from one point to another, in the unit of the heights. The ground beyond the end is too far
// to be seen.
struct GroundRay {
    core::DVec3 start{};
    core::DVec3 end{};
};

struct GroundHit {
    // The cell with the whole part of the point. On the far edge of the ground, the cell before it.
    GridCell cell{};
    core::DVec3 point{};
};

// The first point where the ray goes down into the ground that is drawn (HeightGrid::GroundOf), with its two
// triangles in each cell. Nothing when there is none:
// - only the upper side of the ground counts, so a ray that starts under it first comes out, without a hit,
//   and one that goes along a flat ground, exactly on it, does not go down into it;
// - the last column and the last row of the grid have no ground, and neither does what is outside it;
// - a ray with a number that is not finite, or too long to have a finite length, meets nothing (INV-12).
//
// A point on an edge or on a corner of a triangle counts: no ray that goes down into the ground passes
// between two triangles. The rounding decides only where there is no other triangle to meet: on a crest that
// the ray touches without going down, and exactly on the edge of the map.
//
// It looks only at the cells under the ray, one after the other, which are fewer than the columns and the
// rows of the grid together, for any ray. It asks for no memory (INV-13).
[[nodiscard]] std::optional<GroundHit> FindGround(const HeightGrid& grid, const GroundRay& ray) noexcept;

} // namespace nexum::gridrpg
