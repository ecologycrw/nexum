#pragma once

// The ground of the kit as the GPU takes it. The kit does not know the engine that draws, and the engine does
// not know the kit: the game, which knows both, turns the corners of one into the vertices of the other.

#include <span>
#include <vector>

#include "Nexum/GridRpg/Terrain/GroundParts.hpp"
#include "Nexum/Render/GroundStore.hpp"

namespace mu::ground {

// The vertices of a part of the ground, for GroundStore::UploadMesh: one for each corner, in the same order,
// which is the one that the store asks for.
[[nodiscard]] std::vector<nexum::render::GroundVertex>
VerticesOf(std::span<const nexum::gridrpg::GroundCorner> corners);

} // namespace mu::ground
