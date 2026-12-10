#pragma once

// The palette of bones that the vertex stage of the models reads
// (Engine/Render/Private/Shaders/Model.vert.hlsl): for each bone, the matrix that takes a point of the space
// of the bone to the world, with the placement of the model in it.

#include <array>
#include <span>

#include "Nexum/Core/Math.hpp"

namespace nexum::animation {

// One bone of the palette: the three rows of a 3 × 4 matrix, row 0, then 1, then 2, four values each, 48
// bytes. The fourth row of the matrix is always (0, 0, 0, 1).
struct PaletteBone {
    std::array<float, 12> rows{};

    friend bool operator==(const PaletteBone&, const PaletteBone&) = default;
};

static_assert(sizeof(PaletteBone) == 48);

// Writes placement × pose for each bone, in the order of the bones, without asking for memory. `pose` comes
// from a pose of the module, and `palette` has one bone for each matrix of it.
void WritePalette(std::span<const core::Mat4> pose, const core::Mat4& placement,
                  std::span<PaletteBone> palette);

} // namespace nexum::animation
