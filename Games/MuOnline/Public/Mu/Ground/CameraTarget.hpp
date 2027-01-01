#pragma once

// The point that the camera of the MU follows (the numbers are in GroundNumbers.hpp).

#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"

namespace mu::ground {

// The point of the map that the camera follows for someone who stands on `place`: their own x and y, and the
// height of whoever stands there (HeightGrid::HeightAt). In a cell of the special height, it is a height of
// its own, 1 above that one (the spec of the ground of a map, section 10, "O herói na conta" and "Ajustes").
[[nodiscard]] nexum::core::DVec3 CameraTargetAt(const nexum::gridrpg::HeightGrid& heights,
                                                nexum::core::Vec2 place) noexcept;

} // namespace mu::ground
